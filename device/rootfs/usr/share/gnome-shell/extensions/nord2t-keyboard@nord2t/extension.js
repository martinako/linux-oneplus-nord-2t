// SPDX-License-Identifier: MIT
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import {Extension, InjectionManager} from 'resource:///org/gnome/shell/extensions/extension.js';
import {Keyboard} from 'resource:///org/gnome/shell/ui/keyboard.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

// Share of the screen height. GNOME: 1/3 in landscape and 1/4 in portrait.
const LANDSCAPE = 0.5, PORTRAIT = 0.36;
// On the lock screen, the password is just below the middle: do not cover it.
const LOCKED = 0.4;

// A tap: short and still. The delay gives the application time to focus the text field.
const TAP_MS = 400, TAP_PX = 25, DELAY_MS = 250;

const OWN_TITLEBAR = ['ai.storyteller.wordcraft', 'ai.storyteller.gridcraft'], TITLEBAR_PX = 36;

// The background is only as wide as the keys, and centred.
function resize(keyboard) {
    const m = Main.layoutManager.keyboardMonitor;
    if (!m)
        return;
    const s = keyboard._suggestions;
    const h = Math.round(m.height * (m.width <= m.height ? PORTRAIT : Main.sessionMode.isLocked ? LOCKED : LANDSCAPE));
    const keys = h - (s?.visible ? s.get_preferred_height(-1)[1] : 0);
    keyboard.height = h;
    keyboard.width = Math.min(m.width, Math.round(keys * keyboard._aspectContainer._ratio));
    keyboard.x_expand = true;
    keyboard.x_align = Clutter.ActorAlign.CENTER;
    keyboard.style = keyboard.width < m.width ? 'border-radius: 18px 18px 0 0;' : null;
}

export default class BigKeyboard extends Extension {
    enable() {
        this._injections = new InjectionManager();
        this._injections.overrideMethod(Keyboard.prototype, '_relayout', original => function () {
            original.call(this);
            // Each layout (letters, numbers, emoji) has its own proportions.
            const c = this._aspectContainer;
            if (!Object.hasOwn(c, 'setRatio')) {
                c.setRatio = (...r) => {
                    Object.getPrototypeOf(c).setRatio.apply(c, r);
                    resize(this);
                };
            }
            resize(this);
        });
        // Tapping a field with the keyboard open hid it: GNOME treats that as a toggle.
        this._injections.overrideMethod(Keyboard.prototype, '_onKeyboardStateChanged', original => function (c, state) {
            original.call(this, c, state === Clutter.InputPanelState.TOGGLE ? Clutter.InputPanelState.ON : state);
        });
        this._rebuild();
        Main.sessionMode.connectObject('updated', () => Main.keyboard.keyboardActor?._relayout(), this);
        // Touches at both sides must reach the windows.
        Main.layoutManager.keyboardBox.reactive = false;
        Main.keyboard.keyboardActor?._relayout();
        global.stage.connectObject('captured-event', (_s, ev) => this._onEvent(ev), this);
    }

    // An existing keyboard keeps the old functions: make a new one.
    _rebuild() {
        const k = Main.keyboard;
        if (!k._keyboard)
            return;
        k._keyboard.setCursorLocation(null);
        k._keyboard.destroy();
        k._keyboard = null;
        k._syncEnabled();
    }

    // GNOME only opens the keyboard when the field itself is tapped. Open it too when the tap
    // brings the cursor there in some other way: the magnifier in Files, for example.
    _onEvent(ev) {
        const type = ev.type();
        if (type === Clutter.EventType.TOUCH_BEGIN) {
            const [x, y] = ev.get_coords();
            let a = global.stage.get_actor_at_pos(Clutter.PickMode.REACTIVE, x, y);
            while (a && !(a instanceof Meta.WindowActor))
                a = a.get_parent();
            // nord2t-touch handles the title bar of these applications.
            const w = a?.meta_window;
            if (OWN_TITLEBAR.includes(w?.get_wm_class()) && y - w.get_frame_rect().y < TITLEBAR_PX)
                a = null;
            this._start = a ? {x, y, t: ev.get_time()} : null;
        } else if (type === Clutter.EventType.TOUCH_END && this._start) {
            const {x, y, t} = this._start, [lx, ly] = ev.get_coords();
            this._start = null;
            if (ev.get_time() - t > TAP_MS || Math.hypot(lx - x, ly - y) > TAP_PX)
                return Clutter.EVENT_PROPAGATE;
            this._clear();
            this._delay = GLib.timeout_add(GLib.PRIORITY_DEFAULT, DELAY_MS, () => {
                this._delay = 0;
                if (Main.inputMethod.currentFocus && !Main.keyboard.visible)
                    Main.keyboard.open(Main.layoutManager.focusIndex);
                return GLib.SOURCE_REMOVE;
            });
        }
        return Clutter.EVENT_PROPAGATE;
    }

    _clear() {
        if (this._delay)
            GLib.source_remove(this._delay);
        this._delay = 0;
    }

    disable() {
        this._clear();
        global.stage.disconnectObject(this);
        this._injections.clear();
        this._injections = null;
        Main.layoutManager.keyboardBox.reactive = true;
        Main.sessionMode.disconnectObject(this);
        this._rebuild();
    }
}
