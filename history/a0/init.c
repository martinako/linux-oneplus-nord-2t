// nord2t-linux · prova A0
// /init mínim per al kernel de fàbrica del OnePlus Nord 2T (karen), OxygenOS .3102.
//
// Objectiu: demostrar que el LK accepta un ramdisk propi i que el NOSTRE /init s'executa.
// No toca cap partició. No munta cap emmagatzematge.
//
// Senyals d'èxit (qualsevol n'és prova):
//   1. Al PC apareix un USB 1d6b:0104 amb número de sèrie "NORD2T-A0" i un port sèrie
//      (/dev/ttyACM*) que escriu línies "NORD2T-A0 ...".
//   2. Al cap de A0_SECONDS segons el telèfon reinicia sol cap a fastboot.
//   3. La marca "NORD2T-A0" queda a pstore (pmsg/console) per llegir-la després des d'Android amb root.
//
// Mai retorna: si /init acabés, el kernel faria panic i reiniciaria en 1 s
// (CONFIG_PANIC_TIMEOUT=1), cosa que es confondria amb un retorn a Android.
//
// A0.1 (si existeix /bin/busybox): obre un shell interactiu al port sèrie USB.
//   - Ordre `rb` (enllaç a /init): reinicia cap a fastboot.
//   - El reinici automàtic passa a A0_SHELL_SECONDS; `touch /tmp/stay` el desactiva.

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
#include <linux/reboot.h>

#define TAG "NORD2T-A0"
#define A0_SECONDS 120
#define A0_SHELL_SECONDS 900
#define G "/sys/kernel/config/usb_gadget/a0"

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

// Sense CONFIG_DEVTMPFS: cal crear els nodes a mà a partir de /sys/class/.../dev ("maj:min").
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
    put(G "/strings/0x409/product", "A0 initramfs");
    mkdir(G "/functions/acm.gs0", 0755);
    mkdir(G "/configs/c.1", 0755);
    mkdir(G "/configs/c.1/strings/0x409", 0755);
    put(G "/configs/c.1/strings/0x409/configuration", "acm");
    put(G "/configs/c.1/MaxPower", "500");
    symlink(G "/functions/acm.gs0", G "/configs/c.1/acm.gs0");

    char udc[128] = {0};
    for (int i = 0; i < 20 && !udc[0]; i++) { first_udc(udc, sizeof udc); if (!udc[0]) sleep(1); }
    if (!udc[0]) { say("cap UDC a /sys/class/udc"); return; }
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
        "\r\n*** " TAG ": shell de busybox al Nord 2T ***\r\n"
        "rb = reinici a fastboot | touch /tmp/stay = desactiva el reinici automatic\r\n";
    write(1, banner, sizeof banner - 1);
    char *argv[] = {"sh", "-l", NULL};
    char *envp[] = {"PATH=/bin", "HOME=/", "TERM=vt100", "PS1=nord2t# ", NULL};
    execve("/bin/busybox", argv, envp);
    _exit(127);
}

int main(int argc, char **argv) {
    const char *base = strrchr(argv[0], '/');
    base = base ? base + 1 : argv[0];
    if (argc > 0 && strcmp(base, "rb") == 0) { reboot_bootloader(); return 1; }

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
    say("/init propi en marxa, pid=%d, kernel %s %s", getpid(), u.release, u.version);

    gadget();

    int tty_err = 0;
    for (int i = 0; i < 10 && tty_fd < 0; i++) {
        if (mknode("/sys/class/tty/ttyGS0/dev", "/dev/ttyGS0", S_IFCHR) == 0) {
            tty_fd = open("/dev/ttyGS0", O_RDWR | O_NOCTTY | O_NONBLOCK);
            if (tty_fd < 0) tty_err = errno;
        } else tty_err = errno;
        if (tty_fd < 0) sleep(1);
    }
    say("ttyGS0 %s (errno %d)", tty_fd >= 0 ? "obert" : "NO disponible", tty_err);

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
        say("A0.1: shell pid=%d", sh);
        for (int t = 0; ; t += 5) {
            int st;
            pid_t r;
            while ((r = waitpid(-1, &st, WNOHANG)) > 0)
                if (r == sh) { say("shell acabat (%d), el torno a obrir", st); sleep(1); sh = spawn_shell(); }
            int stay = access("/tmp/stay", F_OK) == 0;
            if (t % 30 == 0)
                say("viu t=%ds, shell=%d, %s", t, sh,
                    stay ? "reinici automatic desactivat" : "reinici automatic actiu");
            if (!stay && t >= A0_SHELL_SECONDS) break;
            sleep(5);
        }
    } else {
        for (int t = 0; t < A0_SECONDS; t += 2) {
            say("viu t=%ds, kernel %s, tty=%s, reinici a fastboot en %ds",
                t, u.release, tty_fd >= 0 ? "ok" : "NO", A0_SECONDS - t);
            sleep(2);
        }
    }

    say("temps esgotat: reinici cap a fastboot (bootloader)");
    reboot_bootloader();
    // Si el reinici falla, no sortim mai (evitem el panic).
    for (;;) pause();
}
