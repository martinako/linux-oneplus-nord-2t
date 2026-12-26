// SPDX-License-Identifier: MIT
/*
 * Minimal /init for the OnePlus Nord 2T: a USB serial port with a BusyBox shell.
 *
 * /init runs it when there is no system to start. It touches no partition and
 * mounts no storage. On the PC, a USB device 1d6b:0104 named "NORD2T-RESCUE"
 * appears, with a serial port (/dev/ttyACM*).
 *
 * After SHELL_SECONDS it reboots to fastboot, unless /tmp/stay exists.
 * It never returns: if it did, the kernel would panic.
 *
 * Other names of this program:
 *   rb               reboot to fastboot
 *   volkey SECONDS   exits with 0 if a volume button is held within that time
 */

#include <dirent.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <linux/input.h>
#include <linux/reboot.h>

#define TAG "NORD2T-RESCUE"
#define NO_SHELL_SECONDS 120
#define SHELL_SECONDS 900
#define G "/sys/kernel/config/usb_gadget/rescue"

static int kmsg_fd = -1, pmsg_fd = -1, tty_fd = -1;

static void say(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf - 2, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\n';
    char line[600];
    int m = snprintf(line, sizeof line, "<0>" TAG ": %.*s", n, buf);
    if (kmsg_fd >= 0) write(kmsg_fd, line, m);
    if (pmsg_fd >= 0) write(pmsg_fd, line + 3, m - 3);
    if (tty_fd >= 0) { write(tty_fd, line + 3, m - 4); write(tty_fd, "\r\n", 2); }
}

static int put(const char *path, const char *val) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) { say("open %s: %s", path, strerror(errno)); return -1; }
    int r = write(fd, val, strlen(val));
    if (r < 0) say("write %s: %s", path, strerror(errno));
    close(fd);
    return r < 0 ? -1 : 0;
}

// Create device nodes by hand from /sys/class/.../dev ("major:minor").
static int mknode(const char *sysdev, const char *node, mode_t type) {
    char b[32] = {0};
    int fd = open(sysdev, O_RDONLY);
    if (fd < 0) return -1;
    read(fd, b, sizeof b - 1);
    close(fd);
    unsigned maj, min;
    if (sscanf(b, "%u:%u", &maj, &min) != 2) return -1;
    unlink(node);
    return mknod(node, type | 0600, makedev(maj, min));
}

static void first_udc(char *out, size_t len) {
    out[0] = 0;
    DIR *d = opendir("/sys/class/udc");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)))
        if (e->d_name[0] != '.') { snprintf(out, len, "%s", e->d_name); break; }
    closedir(d);
}

static void gadget(void) {
    mkdir(G, 0755);
    put(G "/idVendor", "0x1d6b");   // Linux Foundation
    put(G "/idProduct", "0x0104");  // Multifunction Composite Gadget
    put(G "/bcdDevice", "0x0001");
    mkdir(G "/strings/0x409", 0755);
    put(G "/strings/0x409/serialnumber", TAG);
    put(G "/strings/0x409/manufacturer", "nord2t-linux");
    put(G "/strings/0x409/product", "Nord 2T rescue");
    mkdir(G "/functions/acm.gs0", 0755);
    mkdir(G "/configs/c.1", 0755);
    mkdir(G "/configs/c.1/strings/0x409", 0755);
    put(G "/configs/c.1/strings/0x409/configuration", "acm");
    put(G "/configs/c.1/MaxPower", "500");
    symlink(G "/functions/acm.gs0", G "/configs/c.1/acm.gs0");

    char udc[128] = {0};
    for (int i = 0; i < 20 && !udc[0]; i++) { first_udc(udc, sizeof udc); if (!udc[0]) sleep(1); }
    if (!udc[0]) { say("no UDC in /sys/class/udc"); return; }
    say("UDC=%s", udc);
    put(G "/UDC", udc);
}

static void reboot_bootloader(void) {
    sync();
    syscall(SYS_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_RESTART2, "bootloader");
}

static pid_t spawn_shell(void) {
    pid_t p = fork();
    if (p != 0) return p;
    setsid();
    int fd = open("/dev/ttyGS0", O_RDWR);
    if (fd < 0) _exit(1);
    ioctl(fd, TIOCSCTTY, 1);
    dup2(fd, 0); dup2(fd, 1); dup2(fd, 2);
    if (fd > 2) close(fd);
    static const char banner[] =
        "\r\n*** " TAG ": BusyBox shell on the Nord 2T ***\r\n"
        "rb = reboot to fastboot | touch /tmp/stay = no automatic reboot\r\n";
    write(1, banner, sizeof banner - 1);
    char *argv[] = {"sh", "-l", NULL};
    char *envp[] = {"PATH=/bin", "HOME=/", "TERM=vt100", "PS1=nord2t# ", NULL};
    execve("/bin/busybox", argv, envp);
    _exit(127);
}

static int volkey(int seconds) {
    for (int t = 0; t < seconds * 10; t++, usleep(100000)) {
        for (int i = 0; i < 16; i++) {
            char p[32];
            unsigned char k[KEY_MAX / 8 + 1] = {0};
            snprintf(p, sizeof p, "/dev/input/event%d", i);
            int fd = open(p, O_RDONLY | O_NONBLOCK);
            if (fd < 0) continue;
            int ok = ioctl(fd, EVIOCGKEY(sizeof k), k);
            close(fd);
            if (ok >= 0 && ((k[KEY_VOLUMEDOWN / 8] >> KEY_VOLUMEDOWN % 8 | k[KEY_VOLUMEUP / 8] >> KEY_VOLUMEUP % 8) & 1))
                return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *base = strrchr(argv[0], '/');
    base = base ? base + 1 : argv[0];
    if (argc > 0 && strcmp(base, "rb") == 0) { reboot_bootloader(); return 1; }
    if (argc > 1 && strcmp(base, "volkey") == 0) return volkey(argv[1][0] - '0');

    mkdir("/dev", 0755); mkdir("/proc", 0555); mkdir("/sys", 0555);
    mount("tmpfs", "/dev", "tmpfs", 0, "mode=0755");
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    mount("configfs", "/sys/kernel/config", "configfs", 0, NULL);

    mknod("/dev/kmsg", S_IFCHR | 0600, makedev(1, 11));
    mknod("/dev/console", S_IFCHR | 0600, makedev(5, 1));
    mknod("/dev/null", S_IFCHR | 0666, makedev(1, 3));
    kmsg_fd = open("/dev/kmsg", O_WRONLY);
    if (mknode("/sys/class/pmsg/pmsg0/dev", "/dev/pmsg0", S_IFCHR) == 0)
        pmsg_fd = open("/dev/pmsg0", O_WRONLY);

    struct utsname u;
    uname(&u);
    say("running, pid=%d, kernel %s %s", getpid(), u.release, u.version);

    gadget();

    int tty_err = 0;
    for (int i = 0; i < 10 && tty_fd < 0; i++) {
        if (mknode("/sys/class/tty/ttyGS0/dev", "/dev/ttyGS0", S_IFCHR) == 0) {
            tty_fd = open("/dev/ttyGS0", O_RDWR | O_NOCTTY | O_NONBLOCK);
            if (tty_fd < 0) tty_err = errno;
        } else tty_err = errno;
        if (tty_fd < 0) sleep(1);
    }
    say("ttyGS0 %s (errno %d)", tty_fd >= 0 ? "open" : "NOT available", tty_err);

    if (access("/bin/busybox", X_OK) == 0 && tty_fd >= 0) {
        mkdir("/tmp", 01777);
        mount("tmpfs", "/tmp", "tmpfs", 0, NULL);
        pid_t inst = fork();
        if (inst == 0) {
            char *a[] = {"busybox", "--install", "-s", "/bin", NULL};
            execv("/bin/busybox", a);
            _exit(127);
        }
        waitpid(inst, NULL, 0);
        close(tty_fd); tty_fd = -1;
        pid_t sh = spawn_shell();
        say("shell pid=%d", sh);
        for (int t = 0; ; t += 5) {
            int st;
            pid_t r;
            while ((r = waitpid(-1, &st, WNOHANG)) > 0)
                if (r == sh) { say("shell ended (%d), starting it again", st); sleep(1); sh = spawn_shell(); }
            int stay = access("/tmp/stay", F_OK) == 0;
            if (t % 30 == 0)
                say("alive t=%ds, shell=%d, %s", t, sh,
                    stay ? "automatic reboot off" : "automatic reboot on");
            if (!stay && t >= SHELL_SECONDS) break;
            sleep(5);
        }
    } else {
        for (int t = 0; t < NO_SHELL_SECONDS; t += 2) {
            say("alive t=%ds, kernel %s, tty=%s, reboot to fastboot in %ds",
                t, u.release, tty_fd >= 0 ? "ok" : "NO", NO_SHELL_SECONDS - t);
            sleep(2);
        }
    }

    say("time is up: reboot to fastboot");
    reboot_bootloader();
    // If the reboot fails, never return: the kernel would panic.
    for (;;) pause();
}
