/* SPDX-License-Identifier: MIT
 * Read kernel telemetry and render a binary battery using the E Ink worker.
 * The native charger boots from RAM and hands normal boot back to SPL.
 * No raw PMIC writes, no X11, no changes to charging parameters. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <linux/netlink.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "pb626-fuel-gauge.h"

enum { W = 758, H = 1024, SAMPLE_MS = 15000, CONFIRM_MS = 1000 };
static uint8_t image[W * H];
static const char normal_marker[] = "/run/pb626-normal-boot";
static const char charge_marker[] = "/run/pb626-charge-mode";
static const char qualified[] = "/etc/pb626/charge-qualified";
static const char next_boot[] = "/var/lib/pb626/normal-next-boot";
static const char battery[] = "/sys/class/power_supply/axp20x-battery";

static int read_text(const char *path, char *out, size_t size)
{
    FILE *f = fopen(path, "re");
    if (!f)
        return -1;
    int ok = fgets(out, size, f) != NULL;
    fclose(f);
    if (!ok)
        return -1;
    out[strcspn(out, "\r\n")] = 0;
    return 0;
}

static int read_pmic(const char *attr, char *out, size_t size)
{
    char pattern[128];
    snprintf(pattern, sizeof(pattern), "/sys/bus/i2c/devices/*/%s", attr);
    glob_t paths = {0};
    int ret = -1;
    if (!glob(pattern, 0, NULL, &paths) && paths.gl_pathc == 1)
        ret = read_text(paths.gl_pathv[0], out, size);
    globfree(&paths);
    return ret;
}

static int parse_percent(const char *s)
{
    char *end;
    if (!*s || strspn(s, "0123456789") != strlen(s))
        return -1;
    errno = 0;
    long n = strtol(s, &end, 10);
    return !errno && !*end && n >= 0 && n <= 100 ? (int)n : -1;
}

static int external_present(void)
{
    char s[32];
    if (read_pmic("pb626_external_present", s, sizeof(s)))
        return -1;
    if (!strcmp(s, "0")) return 0;
    if (!strcmp(s, "1")) return 1;
    return -1;
}

static int raw_capacity(void)
{
    char path[128], s[32];
    snprintf(path, sizeof(path), "%s/present", battery);
    if (read_text(path, s, sizeof(s)) || strcmp(s, "1"))
        return -1;
    snprintf(path, sizeof(path), "%s/capacity", battery);
    return read_text(path, s, sizeof(s)) ? -1 : parse_percent(s);
}

static int command(const char *program, char *const args[], int limit_ms);
static bool read_full(void);
static bool charger_enabled(void)
{
    char behaviour[64];
    return !read_text("/sys/class/power_supply/axp20x-battery/charge_behaviour",
                      behaviour,sizeof(behaviour)) &&
           (!strcmp(behaviour,"auto") || strstr(behaviour,"[auto]"));
}
static bool read_number(const char *path, int minimum, int maximum, int *value)
{
    char line[64],extra;
    return !read_text(path,line,sizeof(line)) &&
           sscanf(line,"%d %c",value,&extra)==1 && *value>=minimum && *value<=maximum;
}
static bool charge_complete(int level, int present)
{
    int current;
    return level==100 && present==1 &&
           read_number("/sys/class/power_supply/axp20x-battery/current_now",
                       -2000000,2000000,&current) &&
           pb626_charge_complete(raw_capacity(),true,charger_enabled(),read_full(),current);
}
static int capacity(void)
{
    int raw = raw_capacity();
    if (raw < 0) return -1;
    if (getpid() != 1) {
        const char *helper = "/usr/sbin/pb626-device-ctl";
        char *argv[] = {(char *)helper, "charger-battery-tick", NULL};
        if (command(helper, argv, 8000)) return -1;
        char line[160];
        PbBatterySample sample;
        struct timespec boot, active;
        if (read_text("/run/pb626-battery-sample", line, sizeof(line)) ||
            !pb626_sample_parse(line, &sample) ||
            clock_gettime(CLOCK_BOOTTIME, &boot) || clock_gettime(CLOCK_MONOTONIC, &active) ||
            !pb626_sample_fresh(&sample, boot.tv_sec, active.tv_sec, true)) return -1;
        return pb626_sample_percent(sample.soc);
    }
    /* The RAM charger deliberately has no persistent storage. */
    static PbBatterySample old;
    static bool have_old;
    PbBatterySample next = {0};
    char line[96], path[128], extra;
    int current;
    struct timespec boot, active;
    snprintf(path, sizeof(path), "%s/axp209_coulomb", battery);
    if (read_text(path, line, sizeof(line)) ||
        sscanf(line, "%u %d %c", &next.counter, &next.rate, &extra) != 2 ||
        !pb626_counter_rate(next.rate)) return -1;
    snprintf(path, sizeof(path), "%s/current_now", battery);
    if (read_text(path, line, sizeof(line)) ||
        sscanf(line, "%d %c", &current, &extra) != 1 || current < -2000000 || current > 2000000 ||
        clock_gettime(CLOCK_BOOTTIME, &boot) || clock_gettime(CLOCK_MONOTONIC, &active)) return -1;
    next.boot = boot.tv_sec; next.active = active.tv_sec;
    next.usb = external_present();
    if (next.usb != 1) return -1;
    next.flow = current >= 10000 ? 1 : current <= -10000 ? -1 : 0;
    uint8_t design[4];
    FILE *file = fopen("/sys/firmware/devicetree/base/battery/charge-full-design-microamp-hours", "rb");
    if (!file) return -1;
    size_t n = fread(design, 1, sizeof(design), file);
    fclose(file);
    if (n != sizeof(design)) return -1;
    uint32_t full = (uint32_t)design[0] << 24 | (uint32_t)design[1] << 16 |
                    (uint32_t)design[2] << 8 | design[3];
    if (full < 50000 || full > 10000000) return -1;
    next.full = (int)full;
    bool is_full = pb626_charge_complete(raw,true,charger_enabled(),read_full(),current);
    if (have_old && next.active - old.active < 10 && next.rate == old.rate &&
        next.flow == old.flow && !is_full) return pb626_sample_percent(old.soc);
    pb626_estimate_battery(&next, have_old ? &old : NULL, raw, have_old, is_full,
                          next.full / 33);
    old = next; have_old = true;
    return pb626_sample_percent(next.soc);
}

static int make_marker(const char *path)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;
    return close(fd);
}

static int64_t now_ms(void);

enum { COMMAND_TIMEOUT = -2 };

/* Only poll while a helper is running. An uninterruptible kernel ioctl
 * cannot be repaired here; do not launch another renderer after timeout. */
static int command(const char *program, char *const args[], int limit_ms)
{
    pid_t child = fork();
    if (child < 0) return -1;
    if (!child) {
        execv(program, args);
        _exit(127);
    }
    int status;
    int64_t deadline = now_ms() + limit_ms;
    bool expired = false;
    for (;;) {
        pid_t got = waitpid(child, &status, WNOHANG);
        if (got == child)
            return expired ? COMMAND_TIMEOUT :
                   WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
        if (got < 0 && errno != EINTR)
            return -1;
        if (now_ms() >= deadline) {
            if (expired) {
                /* PID 1 owns the remaining service cgroup. Never retry
                 * an un-reaped renderer or acquire a second panel owner. */
                kill(child, SIGKILL);
                return COMMAND_TIMEOUT;
            }
            fprintf(stderr, "PB626 charge: helper timed out: %s\n", program);
            kill(child, SIGKILL);
            expired = true;
            deadline = now_ms() + 3000;
        }
        struct timespec delay = {0, 50000000};
        nanosleep(&delay, NULL);
    }
}

static int systemctl(const char *verb, const char *unit)
{
    char *args[] = {"/usr/bin/systemctl", "--no-block", (char *)verb, (char *)unit, NULL};
    return command(args[0], args, 15000);
}

static int select_normal(void)
{
    if (make_marker(normal_marker))
        return -1;
    if (unlink(charge_marker) && errno != ENOENT)
        return -1;
    return systemctl("start", "multi-user.target");
}

/* Unknown is not a reason to prevent a normal boot. Qualification and
 * the hardware-reported source are BOTH mandatory. */
static bool choose_charger(bool enabled, bool force_normal, const char *source)
{
    return enabled && !force_normal && !strcmp(source, "external");
}

static bool cmdline_normal(void)
{
    char line[4096];
    if (read_text("/proc/cmdline", line, sizeof(line)))
        return false;
    char *save = NULL;
    for (char *w = strtok_r(line, " ", &save); w; w = strtok_r(NULL, " ", &save))
        if (!strcmp(w, "pb626.charge=off") ||
            !strcmp(w, "systemd.unit=multi-user.target") ||
            !strcmp(w, "systemd.unit=rescue.target"))
            return true;
    return false;
}

static int select_boot(void)
{
    bool force = cmdline_normal() || access(normal_marker, F_OK) == 0 ||
        access("/proc/device-tree/chosen/pb626,emmc-root", F_OK) == 0;
    /* A normal, explicit reboot must not re-enter charge mode if the
     * PMIC retains its original startup-source bit across a warm reset. */
    if (access(next_boot, F_OK) == 0) {
        force = true;
        if (unlink(next_boot))
            perror("consume normal-next-boot");
    }
    bool enabled = access(qualified, F_OK) == 0;
    char source[32] = "unknown";
    if (enabled && !force)
        for (int i = 0; i < 20; i++) {
            if (!read_pmic("pb626_boot_source", source, sizeof(source)))
                break;
            struct timespec delay = {0, 100000000};
            nanosleep(&delay, NULL);
        }
    if (!choose_charger(enabled, force, source)) {
        fprintf(stderr, "PB626 boot: normal (PMIC source=%s, qualified=%d)\n", source, enabled);
        return select_normal();
    }
    if (make_marker(charge_marker))
        return -1;
    fprintf(stderr, "PB626 boot: charge-only, external PMIC startup\n");
    if (!systemctl("start", "pb626-charge.target"))
        return 0;
    fprintf(stderr, "PB626 boot: charge target start failed; trying ordinary boot\n");
    return select_normal();
}

static void rect(int x, int y, int w, int h, uint8_t color)
{
    assert(x >= 0 && y >= 0 && w >= 0 && h >= 0 && x + w <= W && y + h <= H);
    for (int row = y; row < y + h; row++)
        memset(image + row * W + x, color, (size_t)w);
}

static void rounded_rect(int x, int y, int width, int height, int radius,
                         int filled, uint8_t shade);

/* Kaarne battery proportions (69x28 body, 6x13 terminal, 5px inset)
 * scaled by nine, without X11, fonts or a dependency on the DE. */
enum { BAT_X = 50, BAT_Y = 342, BAT_W = 621, BAT_H = 252,
       BAT_IN_X = BAT_X + 45, BAT_IN_Y = BAT_Y + 45,
       BAT_IN_W = 531, BAT_IN_H = 162 };
static void charge_battery(int percent)
{
    rounded_rect(BAT_X + 603, BAT_Y + 63, 54, 117, 27, 54, 0);
    rounded_rect(BAT_X, BAT_Y, BAT_W, BAT_H, 72, BAT_W, 0);
    rounded_rect(BAT_X + 27, BAT_Y + 27, BAT_W - 54, BAT_H - 54,
                 45, BAT_W - 54, 255);
    int filled = percent < 0 ? 0 : BAT_IN_W * percent / 100;
    rounded_rect(BAT_IN_X, BAT_IN_Y, BAT_IN_W, BAT_IN_H, 27, filled, 0);
}

/* Seven-segment digits, no font library or X server required. */
static void segments(int x,int y,unsigned int mask)
{
    const int a[7][4] = {{12,0,52,12},{64,12,12,48},{64,72,12,48},
                        {12,120,52,12},{0,72,12,48},{0,12,12,48},{12,60,52,12}};
    for (int i = 0; i < 7; i++)
        if (mask & (1u << i))
            rect(x + a[i][0], y + a[i][1], a[i][2], a[i][3], 0);
}

static void digit(int x,int y,int n)
{
    static const uint8_t bits[] = {0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    segments(x,y,n<0?0x40:bits[n]);
}
static void battery_image(int percent)
{
    memset(image, 255, sizeof(image));
    charge_battery(percent);
    int digits = percent == 100 ? 3 : percent >= 10 || percent < 0 ? 2 : 1;
    int width = digits * 92 + 86;
    int x = (W - width) / 2;
    if (percent < 0) {
        digit(x, 660, -1);
        digit(x + 92, 660, -1);
    } else {
        if (digits == 3) digit(x, 660, 1);
        if (digits >= 2) digit(x + (digits - 2) * 92, 660, percent / 10 % 10);
        digit(x + (digits - 1) * 92, 660, percent % 10);
    }
    x += digits * 92;
    rect(x, 664, 26, 26, 0);
    rect(x + 60, 762, 26, 26, 0);
    for (int i = 0; i < 108; i++)
        rect(x + 72 - i * 66 / 108, 676 + i, 12, 1, 0);
}

static void completed_image(void)
{
    memset(image,255,sizeof(image));
    charge_battery(100);
    /* F U L L in the same binary segment style as the percentage. */
    const unsigned int masks[]={0x71,0x3e,0x38,0x38};
    for (int i=0;i<4;i++) segments((W-352)/2+i*92,660,masks[i]);
}
static int render(int percent, bool completed, bool clean)
{
    if (completed) completed_image(); else battery_image(percent);
    char path[] = "/run/pb626-charge.XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0) return -1;
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        close(fd);
        unlink(path);
        return -1;
    }
    int ok = fprintf(f, "P5\n%d %d\n255\n", W, H) > 0 &&
        fwrite(image, 1, sizeof(image), f) == sizeof(image);
    if (fclose(f)) ok = 0;
    char *args[] = {"/usr/bin/pb626-epd", "/lib/firmware/pb626/default.wbf",
        clean ? "full" : "partial", path, NULL};
    int ret = ok ? command(args[0], args, 45000) : -1;
    if (ret && ret != COMMAND_TIMEOUT && ok && !clean) {
        /* The chosen factory waveform can reject a transition in partial
         * mode. Reacquire the panel through the ordinary full-quality
         * recovery path instead of abandoning the charging session. */
        args[2] = "full";
        ret = command(args[0], args, 45000);
    }
    unlink(path);
    return ret;
}

static int input_named(const char *expected)
{
    glob_t g = {0};
    int found = -1;
    if (!glob("/dev/input/event*", 0, NULL, &g))
        for (size_t i = 0; i < g.gl_pathc; i++) {
            int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) continue;
            char name[128] = {0};
            if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) >= 0 &&
                !strcmp(name, expected)) {
                found = fd;
                break;
            }
            close(fd);
        }
    globfree(&g);
    return found;
}

static int uevents(void)
{
    int fd = socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK,
                    NETLINK_KOBJECT_UEVENT);
    if (fd < 0) return -1;
    struct sockaddr_nl addr = {.nl_family = AF_NETLINK, .nl_groups = 1};
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr))) {
        close(fd);
        return -1;
    }
    return fd;
}

/* Notifications are hints; only fresh kernel telemetry drives decisions. */
static bool power_event(int fd)
{
    char buf[8192];
    bool found = false;
    for (;;) {
        struct sockaddr_nl addr = {0};
        socklen_t len = sizeof(addr);
        ssize_t n = recvfrom(fd, buf, sizeof(buf), 0, (struct sockaddr *)&addr, &len);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == ENOBUFS) found = true;
            break;
        }
        if (addr.nl_pid != 0) continue;
        for (ssize_t i = 0; i < n;) {
            size_t l = strnlen(buf + i, (size_t)(n - i));
            if (l == strlen("SUBSYSTEM=power_supply") &&
                !memcmp(buf + i, "SUBSYSTEM=power_supply", l))
                found = true;
            i += (ssize_t)l + 1;
        }
    }
    return found;
}

static int64_t now_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t))
        return 0;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

enum action { WAIT, DRAW_FULL, DRAW_PARTIAL, POWER_OFF, BOOT_NORMAL, TELEMETRY_ERROR };
struct charge_state {
    int last, updates, failures;
    int64_t absent_since, next;
    bool armed, last_full;
};

/* All decisions use actual PMIC presence, not the uevent's payload.
 * Two absent samples separated by one second are required. A reconnect
 * or unknown sample cancels the decision. A missing gauge does not
 * mean a missing battery or an unplug. */
static enum action sample(struct charge_state *s, int64_t now, int present, int level,bool complete)
{
    if (present < 0) {
        s->absent_since = -1;
        s->next = now + CONFIRM_MS;
        return ++s->failures >= 3 ? TELEMETRY_ERROR : WAIT;
    }
    s->failures = 0;
    if (!present) {
        if (s->absent_since < 0) s->absent_since = now;
        s->next = s->absent_since + CONFIRM_MS;
        return now >= s->next ? POWER_OFF : WAIT;
    }
    s->absent_since = -1;
    s->next = now + SAMPLE_MS;
    if (level == s->last && complete==s->last_full) return WAIT;
    return s->updates % 10 == 0 ? DRAW_FULL : DRAW_PARTIAL;
}

static enum action key_action(struct charge_state *s, int value)
{
    if (value == 0) s->armed = true;
    if (value == 1 && s->armed) {
        s->armed = false;
        return BOOT_NORMAL;
    }
    return WAIT;
}

static int run_charge(void)
{
    if (access(charge_marker, F_OK) || access(normal_marker, F_OK) == 0)
        return -1;
    int key = input_named("axp20x-pek"), events = uevents();
    /* Do not strand the user in a target with no power-button path. */
    if (key < 0 || events < 0)
        return -1;
    unsigned long pressed[(KEY_MAX / (8 * sizeof(unsigned long))) + 1] = {0};
    struct charge_state s = { .last = -2, .absent_since = -1 };
    if (ioctl(key, EVIOCGKEY(sizeof(pressed)), pressed) < 0)
        return -1;
    s.armed = !(pressed[KEY_POWER / (8 * sizeof(unsigned long))] &
                (1ul << (KEY_POWER % (8 * sizeof(unsigned long)))));
    struct pollfd p[] = {{key, POLLIN, 0}, {events, POLLIN, 0}};
    for (;;) {
        int64_t wait = s.next - now_ms();
        int ret = poll(p, 2, wait > 0 ? (int)wait : 0);
        if (ret < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (p[0].revents & (POLLERR | POLLHUP | POLLNVAL) ||
            p[1].revents & (POLLERR | POLLHUP | POLLNVAL))
            return -1;
        if (p[0].revents & POLLIN) {
            struct input_event e;
            while (read(key, &e, sizeof(e)) == sizeof(e)) {
                if (e.type != EV_KEY || e.code != KEY_POWER) continue;
                if (key_action(&s, e.value) == BOOT_NORMAL) {
                    close(key); close(events);
                    /* No reboot, no reliance on the PMIC startup bit again. */
                    return select_normal();
                }
            }
        }
        if ((p[1].revents & POLLIN) && power_event(events))
            s.next = 0;
        int64_t now = now_ms();
        if (now < s.next) continue;
        int present = external_present();
        int level = present == 1 ? capacity() : -1;
        bool complete=charge_complete(level,present);
        enum action act = sample(&s, now, present, level,complete);
        if (act == POWER_OFF) {
            /* Check again immediately before committing to shutdown.
             * Existing poweroff-screen restores the configured image. */
            int final = external_present();
            if (final != 0) {
                s.absent_since = -1;
                s.next = 0;
                continue;
            }
            /* The normal board service is not active in this target. */
            const char *helper = "/usr/sbin/pb626-device-ctl";
            char *argv[] = {(char *)helper, "reset-charge-policy", NULL};
            if (command(helper, argv, 8000))
                fputs("PB626 charge: battery checkpoint failed\n", stderr);
            if (external_present()!=0) {
                s.absent_since=-1; s.next=0;
                continue;
            }
            close(key); close(events);
            return systemctl("poweroff", NULL);
        }
        if (act == TELEMETRY_ERROR) {
            fprintf(stderr, "PB626 charge: repeated PMIC read failure; normal boot fallback\n");
            return -1;
        }
        if (act == DRAW_FULL || act == DRAW_PARTIAL) {
            if (render(level,complete,act == DRAW_FULL))
                return -1;
            s.last = level;
            s.last_full=complete;
            s.updates++;
            /* An unplug may have happened during the physical scan. */
            s.next = 0;
        }
    }
}

enum { LIGHT_MS = 3000, EARLY_SAMPLE_MS = 2000, GLYPH_SIDE = 128, GLYPH_BYTES = 1 + 128 * 16 };
static const char glyph_chars[] = "0123456789%-FUL";
static uint8_t glyph_masks[sizeof(glyph_chars) - 1][GLYPH_BYTES];
static const char frame_path[] = "/run/charge.pgm";
static const char backlight[] = "/sys/class/backlight/backlight";

static int write_setting(const char *path, const char *value)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    size_t count = strlen(value);
    ssize_t written = write(fd, value, count);
    close(fd);
    return written == (ssize_t)count ? 0 : -1;
}

static void charge_light(bool on)
{
    char brightness[128], power[128];
    snprintf(brightness, sizeof(brightness), "%s/brightness", backlight);
    snprintf(power, sizeof(power), "%s/bl_power", backlight);
    if (!on)
        write_setting(power, "4\n");
    if (!write_setting(brightness, on ? "1\n" : "0\n") && on)
        write_setting(power, "0\n");
}

static void rounded_rect(int x, int y, int width, int height, int radius,
                         int filled, uint8_t shade)
{
    for (int row = 0; row < height; row++) {
        int edge = row < height / 2 ? row : height - 1 - row;
        int inset = 0;
        int dy = 2 * (radius - edge) - 1;
        while (edge < radius && inset < radius) {
            int dx = 2 * (radius - inset) - 1;
            if (dx * dx + dy * dy <= 4 * radius * radius)
                break;
            inset++;
        }
        int end = filled < width - inset ? filled : width - inset;
        if (end > inset)
            rect(x + inset, y + row, end - inset, 1, shade);
    }
}

static void early_image(int level, bool full)
{
    memset(image, 255, sizeof(image));
    charge_battery(full ? 100 : level);
    char label[5];
    if (full)
        strcpy(label, "FULL");
    else if (level < 0)
        strcpy(label, "--%");
    else
        snprintf(label, sizeof(label), "%u%%", (unsigned)level % 101);
    int width = 0;
    for (const char *c = label; *c; c++)
        width += glyph_masks[strchr(glyph_chars, *c) - glyph_chars][0];
    int x = (W - width) / 2;
    for (const char *c = label; *c; c++) {
        const uint8_t *glyph = glyph_masks[strchr(glyph_chars, *c) - glyph_chars];
        for (int row = 0; row < GLYPH_SIDE; row++)
            for (int col = 0; col < GLYPH_SIDE; col++)
                if (glyph[1 + row * 16 + col / 8] & (0x80 >> (col % 8)))
                    image[(615 + row) * W + x + col] = 0;
        x += glyph[0];
    }
}

static pid_t early_draw(int level, bool full, bool clean)
{
    early_image(level, full);
    FILE *frame = fopen(frame_path, "wbe");
    if (!frame)
        return -1;
    bool ok = fprintf(frame, "P5\n%d %d\n255\n", W, H) > 0 &&
        fwrite(image, 1, sizeof(image), frame) == sizeof(image);
    if (fclose(frame) || !ok)
        return -1;
    pid_t child = fork();
    if (child == 0) {
        int nullfd = open("/dev/null", O_RDWR | O_CLOEXEC);
        if (nullfd < 0)
            _exit(1);
        for (int fd = 0; fd <= 2; fd++)
            if (dup2(nullfd, fd) < 0)
                _exit(1);
        setenv("PB626_EPD_RENDER", "indexed", 1);
        execl("/epd", "/epd", "/default.wbf", clean ? "full" : "partial",
              frame_path, (char *)NULL);
        _exit(1);
    }
    return child;
}

static bool normal_key(unsigned int code)
{
    return code == KEY_LEFT || code == KEY_RIGHT || code == KEY_HOME ||
           code == KEY_MENU || code == KEY_POWER;
}

static bool read_full(void)
{
    char status[24];
    return !read_text("/sys/class/power_supply/axp20x-battery/status", status, sizeof(status)) &&
        !strcmp(status, "Full");
}

/* The renderer is the only transient child. Input handling and the light
 * deadline remain live while the panel is scanning. */
static bool early_charge(void)
{
    FILE *font = fopen("/glyphs", "rbe");
    if (!font)
        return false;
    size_t size = fread(glyph_masks, 1, sizeof(glyph_masks), font);
    fclose(font);
    if (size != sizeof(glyph_masks))
        return false;
    FILE *wbf = fopen("/default.wbf", "rbe");
    if (!wbf)
        return false;
    uint8_t header[8];
    size = fread(header, 1, sizeof(header), wbf);
    fclose(wbf);
    /* An unpersonalized image can still boot the ordinary system. */
    if (size != sizeof(header) || !memcmp(header, "PB626_FA", sizeof(header)))
        return false;

    static const char *const inputs[] = {
        "GPIO Keys", "1c22800.lradc", "axp20x-pek", "ELAN eKTF2227 Touchscreen"
    };
    struct pollfd p[] = {{-1, POLLIN, 0}, {-1, POLLIN, 0}, {-1, POLLIN, 0},
                         {-1, POLLIN, 0}, {uevents(), POLLIN, 0}};
    struct charge_state s = {.last = -2, .absent_since = -1};
    pid_t drawing = 0;
    int64_t light_deadline = 0, draw_deadline = 0, draw_retry = 0;
    int64_t input_retry = 0;
    int rendered = -2, desired = -1, target = -1, partial_updates = 0;
    bool rendered_full = false, desired_full = false, target_full = false;
    bool force_clean = true, pending_sample = true, quit = false, unplugged = false;
    charge_light(false);
    while (!quit) {
        int64_t now = now_ms();
        if (now >= input_retry) {
            for (size_t i = 0; i < sizeof(inputs) / sizeof(*inputs); i++)
                if (p[i].fd < 0)
                    p[i].fd = input_named(inputs[i]);
            input_retry = now + EARLY_SAMPLE_MS;
        }
        if (light_deadline && now >= light_deadline) {
            charge_light(false);
            light_deadline = 0;
        }
        if (drawing > 0) {
            int status;
            pid_t ended = waitpid(drawing, &status, WNOHANG);
            if (ended == drawing) {
                drawing = 0;
                if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                    rendered = target;
                    rendered_full = target_full;
                    partial_updates = force_clean ? 0 : partial_updates + 1;
                    force_clean = false;
                } else {
                    force_clean = true;
                    draw_retry = now + EARLY_SAMPLE_MS;
                }
            } else if (ended < 0 && errno == ECHILD) {
                drawing = 0;
                force_clean = true;
                draw_retry = now + EARLY_SAMPLE_MS;
            } else if (draw_deadline && now >= draw_deadline) {
                kill(drawing, SIGKILL);
                draw_deadline = 0;
            }
        }
        if (pending_sample || now >= s.next) {
            pending_sample = false;
            int present = external_present();
            int level = present == 1 ? capacity() : -1;
            bool complete=charge_complete(level,present);
            enum action act = sample(&s, now, present, level,complete);
            if (act == POWER_OFF) {
                if (external_present() == 0) {
                    unplugged = true;
                    break;
                }
                s.absent_since = -1;
                s.next = 0;
            } else if (act == TELEMETRY_ERROR) {
                s.failures = 1;
                s.next = now + EARLY_SAMPLE_MS;
            } else if (present == 1) {
                /* Retain the fast fallback if uevents are unavailable.
                 * Full cells need fewer polls; keys and unplug events stay live. */
                s.next = now + (complete && p[4].fd>=0 ? SAMPLE_MS : EARLY_SAMPLE_MS);
                desired_full = complete;
                desired = desired_full ? 100 : level;
            }
        }
        if (!drawing && now >= draw_retry && s.absent_since < 0 && !s.failures &&
            (force_clean || desired != rendered || desired_full != rendered_full)) {
            target = desired;
            target_full = desired_full;
            force_clean = force_clean || partial_updates >= 9;
            drawing = early_draw(target, target_full, force_clean);
            if (drawing < 0) {
                drawing = 0;
                draw_retry = now + EARLY_SAMPLE_MS;
            } else {
                draw_deadline = now + 45000;
            }
        }
        int64_t next = s.next;
        for (size_t i=0;i<4;i++)
            if (p[i].fd<0 && input_retry<next) next=input_retry;
        if (p[4].fd<0 && now+EARLY_SAMPLE_MS<next) next=now+EARLY_SAMPLE_MS;
        if (light_deadline && light_deadline < next)
            next = light_deadline;
        if (drawing > 0 && draw_deadline && now + 50 < next)
            next = now + 50;
        int ready = poll(p, sizeof(p) / sizeof(*p), next > now ? (int)(next - now) : 0);
        if (ready < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        for (unsigned int i = 0; i < 4; i++) {
            if (p[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                close(p[i].fd);
                p[i].fd = -1;
                continue;
            }
            if (!(p[i].revents & POLLIN))
                continue;
            struct input_event e;
            while (read(p[i].fd, &e, sizeof(e)) == sizeof(e)) {
                if (e.type != EV_KEY || e.value != 1)
                    continue;
                if (i == 3 && e.code == BTN_TOUCH) {
                    charge_light(true);
                    light_deadline = now_ms() + LIGHT_MS;
                } else if (i < 3 && normal_key(e.code)) {
                    quit = true;
                    break;
                }
            }
            if (quit)
                break;
        }
        if ((p[4].revents & POLLIN) && power_event(p[4].fd))
            pending_sample = true;
        if (p[4].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            close(p[4].fd);
            p[4].fd = -1;
            pending_sample=true;
        }
    }
    charge_light(false);
    for (size_t i = 0; i < sizeof(p) / sizeof(*p); i++)
        if (p[i].fd >= 0)
            close(p[i].fd);
    if (drawing > 0) {
        kill(drawing, SIGKILL);
        int64_t end = now_ms() + 3000;
        while (waitpid(drawing, NULL, WNOHANG) == 0 && now_ms() < end) {
            struct timespec pause = {0, 50000000};
            nanosleep(&pause, NULL);
        }
    }
    int present = unplugged ? external_present() : -1;
    if (present == 0) {
        reboot(RB_POWER_OFF);
        for (;;)
            pause();
    }
    return present == 1;
}

static void mount_or_stop(const char *source, const char *dest, const char *fs,
                          unsigned long flags)
{
    if (!mount(source, dest, fs, flags, NULL))
        return;
    perror(dest);
    for (;;)
        pause();
}

static void early_boot(void)
{
    mount_or_stop("devtmpfs", "/dev", "devtmpfs", MS_NOSUID);
    mount_or_stop("sysfs", "/sys", "sysfs", MS_NOSUID | MS_NODEV | MS_NOEXEC);
    while (early_charge())
        continue;
    /* The AXP209 reboot notifier tells SPL to choose the ordinary DT. */
    reboot(RB_AUTOBOOT);
    for (;;)
        pause();
}

static void self_test(void)
{
    char *ok[] = {"/bin/sh", "-c", "exit 0", NULL};
    char *bad[] = {"/bin/sh", "-c", "exit 7", NULL};
    char *slow[] = {"/bin/sleep", "5", NULL};
    assert(command(ok[0], ok, 2000) == 0);
    assert(command(bad[0], bad, 2000) == -1);
    assert(command(slow[0], slow, 100) == COMMAND_TIMEOUT);
    assert(parse_percent("0") == 0 && parse_percent("100") == 100);
    assert(parse_percent("101") == -1 && parse_percent("-1") == -1 &&
           parse_percent("5x") == -1 && parse_percent("") == -1);
    assert(choose_charger(true, false, "external"));
    assert(!choose_charger(false, false, "external"));
    assert(!choose_charger(true, true, "external"));
    assert(!choose_charger(true, false, "nonexternal"));
    assert(!choose_charger(true, false, "unknown"));
    for (int n = -1; n <= 100; n++) {
        battery_image(n);
        assert(image[0] == 255 && image[BAT_Y * W + BAT_X + BAT_W / 2] == 0);
        unsigned int black = 0;
        for (int x = BAT_IN_X; x < BAT_IN_X + BAT_IN_W; x++)
            black += image[(BAT_IN_Y + BAT_IN_H / 2) * W + x] == 0;
        assert(black == (unsigned int)(n < 0 ? 0 : BAT_IN_W * n / 100));
        for (size_t i = 0; i < sizeof(image); i++)
            assert(image[i] == 0 || image[i] == 255);
        early_image(n, false);
        black = 0;
        for (int x = BAT_IN_X; x < BAT_IN_X + BAT_IN_W; x++)
            black += image[(BAT_IN_Y + BAT_IN_H / 2) * W + x] == 0;
        assert(black == (unsigned int)(n < 0 ? 0 : BAT_IN_W * n / 100));
        for (size_t i = 0; i < sizeof(image); i++)
            assert(image[i] == 0 || image[i] == 255);
    }
    glyph_masks[strchr(glyph_chars, 'F') - glyph_chars][1] = 0x80;
    glyph_masks[strchr(glyph_chars, 'F') - glyph_chars][0] = 60;
    early_image(100, true);
    assert(image[615 * W + (W - 60) / 2] == 0);
    assert(normal_key(KEY_MENU) && normal_key(KEY_HOME) && normal_key(KEY_LEFT)
        && normal_key(KEY_RIGHT) && normal_key(KEY_POWER) && !normal_key(BTN_TOUCH));
    struct charge_state s = { .last = -2, .absent_since = -1, .armed = true };
    assert(sample(&s, 0, 1, 0,false) == DRAW_FULL);
    s.last = 0; s.updates = 1;
    assert(sample(&s, 10, 1, 0,false) == WAIT && s.next == 15010);
    assert(sample(&s, 100, 1, 1,false) == DRAW_PARTIAL);
    assert(sample(&s, 1000, 0, -1,false) == WAIT && s.next == 2000);
    assert(sample(&s, 1500, 0, -1,false) == WAIT);
    assert(sample(&s, 1999, 1, 1,false) == DRAW_PARTIAL);
    assert(sample(&s, 2100, 0, -1,false) == WAIT);
    assert(sample(&s, 3100, 0, -1,false) == POWER_OFF);
    assert(sample(&s, 3101, -1, -1,false) == WAIT && s.absent_since == -1);
    assert(sample(&s, 4101, -1, -1,false) == WAIT);
    assert(sample(&s, 5101, -1, -1,false) == TELEMETRY_ERROR);
    assert(sample(&s, 5200, 1, -1,false) == DRAW_PARTIAL && s.failures == 0);
    s.last = -1; s.updates = 10;
    assert(sample(&s, 5300, 1, 100,false) == DRAW_FULL);
    s.last=100;s.updates=11;
    assert(sample(&s,5400,1,100,false)==WAIT);
    assert(sample(&s,5500,1,100,true)==DRAW_PARTIAL);
    s.last_full=true;
    assert(sample(&s,5600,1,100,true)==WAIT);
    assert(sample(&s,5700,1,100,false)==DRAW_PARTIAL);
    assert(pb626_charge_complete(100,true,true,true,0));
    assert(!pb626_charge_complete(100,true,true,false,0));
    assert(!pb626_charge_complete(100,true,true,true,230000));
    assert(!pb626_charge_complete(100,true,false,true,0));
    assert(!pb626_charge_complete(100,false,true,true,0));
    assert(!pb626_charge_complete(99,true,true,true,0));
    completed_image();
    assert(image[660*W+(W-352)/2+12]==0);
    assert(key_action(&s, 2) == WAIT);
    assert(key_action(&s, 1) == BOOT_NORMAL);
    assert(key_action(&s, 1) == WAIT);
    assert(key_action(&s, 0) == WAIT);
    assert(key_action(&s, 1) == BOOT_NORMAL);
    puts("PB626 charger transitions, unplug/reconnect, faults, key and 0..100% bitmap tests passed");
}

int main(int argc, char **argv)
{
    if (getpid() == 1 && !strcmp(argv[0], "/init"))
        early_boot();
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "--self-test")) { self_test(); return 0; }
    if (!strcmp(argv[1], "probe")) {
        char source[32] = "unknown";
        if (read_pmic("pb626_boot_source", source, sizeof(source)))
            strcpy(source, "unknown");
        int key = input_named("axp20x-pek");
        printf("boot_source=%s\nexternal_present=%d\ncapacity=%d\npek_available=%d\nqualified=%d\n",
               source, external_present(), raw_capacity(), key >= 0, access(qualified, F_OK) == 0);
        if (key >= 0) close(key);
        const char *const names[]={"battery_status","charge_behaviour","battery_current_uA",
            "battery_voltage_uV","usb_current_uA","usb_voltage_uV","charge_current_set_uA",
            "charge_current_max_uA","usb_input_limit_uA","battery_temp_dC","battery_health"};
        const char *const paths[]={"/sys/class/power_supply/axp20x-battery/status",
            "/sys/class/power_supply/axp20x-battery/charge_behaviour",
            "/sys/class/power_supply/axp20x-battery/current_now",
            "/sys/class/power_supply/axp20x-battery/voltage_now",
            "/sys/class/power_supply/axp20x-usb/current_now",
            "/sys/class/power_supply/axp20x-usb/voltage_now",
            "/sys/class/power_supply/axp20x-battery/constant_charge_current",
            "/sys/class/power_supply/axp20x-battery/constant_charge_current_max",
            "/sys/class/power_supply/axp20x-usb/input_current_limit",
            "/sys/class/power_supply/axp20x-battery/temp",
            "/sys/class/power_supply/axp20x-battery/health"};
        for (size_t i=0;i<sizeof(names)/sizeof(*names);i++) {
            char v[64];
            printf("%s=%s\n",names[i],read_text(paths[i],v,sizeof(v))?"unknown":v);
        }
        printf("hardware_full=%d\n",charge_complete(100,external_present()));
        return 0;
    }
    if (!strcmp(argv[1], "select")) return select_boot() ? 1 : 0;
    if (!strcmp(argv[1], "normal")) return select_normal() ? 1 : 0;
    if (!strcmp(argv[1], "run")) return run_charge() ? 1 : 0;
    if (!strcmp(argv[1], "reboot-marker")) {
        if (access(qualified, F_OK)) return 0;
        int ret = make_marker(next_boot);
        if (!ret) sync();
        return ret ? 1 : 0;
    }
    return 2;
}
