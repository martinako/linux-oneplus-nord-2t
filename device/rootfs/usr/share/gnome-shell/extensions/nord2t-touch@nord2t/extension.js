// SPDX-License-Identifier: MIT
import Clutter from 'gi://Clutter';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import St from 'gi://St';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

// Press and hold on a window: a circle appears. Lift the finger for a right click. Move it and the
// circle follows; on lifting, it drags with the left button (tabs, files, text).
// Everything happens after lifting: while a finger is down, GNOME hides the pointer and cuts the drag.
const HOLD_MS = 420;
// A real finger trembles: up to about 3 mm counts as still.
const TREMBLE_PX = 40;
const STEP_MS = 30, STEPS = 12, CIRCLE_PX = 90;
// Fewer and bigger icons per page. GNOME: 3x8 in landscape and 8x3 in portrait.
const GRID = [{rows: 2, columns: 6}, {rows: 5, columns: 3}];
const SWIPE_PX = 40;
// Applications that draw their own title bar and there only listen to the mouse.
const OWN_TITLEBAR = ['ai.storyteller.wordcraft', 'ai.storyteller.gridcraft'], TITLEBAR_PX = 36;

const now = () => GLib.get_monotonic_time();
const windows = () => global.get_window_actors().length;

export default class Touch extends Extension {
    enable() {
        const seat = global.stage.context.get_backend().get_default_seat();
        this._mouse = seat.create_virtual_device(Clutter.InputDeviceType.POINTER_DEVICE);
        this._circle = new St.Widget({
            width: CIRCLE_PX, height: CIRCLE_PX, visible: false, reactive: false,
            style: `border-radius: ${CIRCLE_PX / 2}px; border: 3px solid white; background-color: rgba(53, 132, 228, 0.35);`,
        });
        Main.uiGroup.add_child(this._circle);
        this._grabber = new Clutter.Actor({reactive: true});
        Main.uiGroup.add_child(this._grabber);
        this._touch = null;
        this._queue = [];
        global.stage.connectObject('captured-event', (_s, ev) => this._onEvent(ev), this);
        this._setGrid(GRID);
        this._addSwipe();
    }

    _onEvent(ev) {
        switch (ev.type()) {
        case Clutter.EventType.TOUCH_BEGIN:
            // A second finger cancels. Fingers are not counted: when a GNOME gesture takes the touch,
            // TOUCH_END never arrives and the count would not go back to zero.
            if (this._touch)
                this._cancel();
            else
                this._begin(...ev.get_coords());
            break;
        case Clutter.EventType.TOUCH_UPDATE:
            this._move(...ev.get_coords());
            break;
        case Clutter.EventType.TOUCH_END:
            this._lift();
            break;
        case Clutter.EventType.TOUCH_CANCEL:
            this._cancel();
            break;
        }
        return Clutter.EVENT_PROPAGATE;
    }

    _begin(x, y) {
        // Only on windows: the desktop, the dock and the keyboard already do this themselves.
        let a = global.stage.get_actor_at_pos(Clutter.PickMode.REACTIVE, x, y);
        while (a && !(a instanceof Meta.WindowActor))
            a = a.get_parent();
        if (!a)
            return;
        const w = a.meta_window;
        const titlebar = OWN_TITLEBAR.includes(w.get_wm_class()) && y - w.get_frame_rect().y < TITLEBAR_PX;
        this._touch = {x, y, lx: x, ly: y, n: windows(), held: titlebar, dragging: false, titlebar: titlebar ? w : null};
        if (titlebar)
            return;
        this._holdId = GLib.timeout_add(GLib.PRIORITY_DEFAULT, HOLD_MS, () => {
            this._holdId = 0;
            this._touch.held = true;
            this._withdraw();
            this._place(x, y);
            this._circle.show();
            return GLib.SOURCE_REMOVE;
        });
    }

    // While a finger is on it, the application ignores the mouse. An instant grab cancels its
    // touch; we keep seeing it from the stage.
    _withdraw() {
        global.stage.grab(this._grabber).dismiss();
    }

    _place(x, y) {
        Main.uiGroup.set_child_above_sibling(this._circle, null);
        this._circle.set_position(x - CIRCLE_PX / 2, y - CIRCLE_PX / 2);
    }

    _move(x, y) {
        const t = this._touch;
        if (!t)
            return;
        [t.lx, t.ly] = [x, y];
        if (Math.hypot(x - t.x, y - t.y) > TREMBLE_PX) {
            if (!t.held) {
                this._cancel();
                return;
            }
            t.dragging = true;
            if (!t.titlebar)
                this._circle.show();
            else if (t.titlebar.is_maximized())
                t.titlebar.unmaximize();
        }
        if (t.dragging && t.titlebar) {
            const f = t.titlebar.get_frame_rect();
            t.titlebar.move_frame(true, Math.round(x - f.width / 2), Math.round(y - TITLEBAR_PX / 2));
        } else if (t.dragging) {
            this._place(x, y);
        }
    }

    _lift() {
        const t = this._touch;
        this._cancel();
        // Some applications already open the menu themselves.
        if (!t?.held || windows() > t.n)
            return;
        console.log(`nord2t-touch: ${t.dragging ? 'drag' : t.titlebar ? 'click' : 'menu'} at ${t.x | 0},${t.y | 0}`);
        if (t.dragging && t.titlebar) {
            // Dropped at the very top, it fills the screen again.
            if (t.ly < Main.panel.height + TITLEBAR_PX / 2)
                t.titlebar.maximize();
            return;
        }
        const button = t.dragging || t.titlebar ? Clutter.BUTTON_PRIMARY : Clutter.BUTTON_SECONDARY;
        this._do(() => this._goTo(t.x, t.y));
        this._do(() => this._button(button, true));
        if (t.dragging) {
            for (let i = 1; i <= STEPS; i++)
                this._do(() => this._goTo(t.x + (t.lx - t.x) * i / STEPS, t.y + (t.ly - t.y) * i / STEPS));
            this._do(() => {});
        }
        this._do(() => this._button(button, false));
    }

    _goTo(x, y) {
        this._mouse.notify_absolute_motion(now(), x, y);
    }

    _button(button, held) {
        this._mouse.notify_button(now(), button,
            held ? Clutter.ButtonState.PRESSED : Clutter.ButtonState.RELEASED);
    }

    // Actions in order and spaced out: the window must see the pointer arrive before the button.
    _do(action) {
        this._queue.push(action);
        this._queueId ||= GLib.timeout_add(GLib.PRIORITY_DEFAULT, STEP_MS, () => {
            this._queue.shift()();
            if (this._queue.length)
                return GLib.SOURCE_CONTINUE;
            this._queueId = 0;
            return GLib.SOURCE_REMOVE;
        });
    }

    _clearHold() {
        if (this._holdId)
            GLib.source_remove(this._holdId);
        this._holdId = 0;
    }

    // Another finger, or the finger moved too early.
    _cancel() {
        this._clearHold();
        this._circle.hide();
        this._touch = null;
    }

    _setGrid(modes) {
        const g = Main.overview._overview?.controls?.appDisplay?._grid;
        if (!g)
            return;
        g.layout_manager.disconnectObject(this);
        // GNOME does not lay the icons out again when the number of rows changes: the extra ones were cut off.
        g.layout_manager.connectObject('notify::rows-per-page', () => {
            this._relayoutId ||= GLib.idle_add(GLib.PRIORITY_DEFAULT, () => {
                this._relayoutId = 0;
                g.layout_manager._updatePages();
                g.queue_relayout();
                return GLib.SOURCE_REMOVE;
            });
        }, this);
        g._currentMode = -1;
        g.setGridModes(modes);
        if (!modes)
            g.layout_manager.disconnectObject(this);
    }

    // The application pages are side by side; let swiping up and down turn them too.
    _addSwipe() {
        this._apps = Main.overview._overview?.controls?.appDisplay;
        if (!this._apps)
            return;
        let dy = 0;
        this._pan = new Clutter.PanGesture({panAxis: Clutter.PanAxis.Y, minNPoints: 1, maxNPoints: 1});
        this._pan.connect('recognize', () => (dy = 0));
        this._pan.connect('pan-update', g => (dy += g.get_delta_abs().get_y()));
        this._pan.connect('end', () => {
            if (Math.abs(dy) > SWIPE_PX)
                this._apps.goToPage(this._apps._grid.currentPage - Math.sign(dy));
        });
        this._apps._scrollView.add_action_full('nord2t-swipe', Clutter.EventPhase.CAPTURE, this._pan);
    }

    disable() {
        global.stage.disconnectObject(this);
        this._clearHold();
        for (const id of [this._queueId, this._relayoutId]) {
            if (id)
                GLib.source_remove(id);
        }
        // An unfinished drag would leave the button pressed.
        if (this._queue.length)
            this._button(Clutter.BUTTON_PRIMARY, false);
        this._queueId = this._relayoutId = 0;
        this._queue = [];
        this._circle.destroy();
        this._grabber.destroy();
        if (this._pan)
            this._apps._scrollView.remove_action(this._pan);
        this._setGrid(null);
        this._touch = this._mouse = this._circle = this._grabber = this._pan = this._apps = null;
    }
}
