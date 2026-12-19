/* macos-window-switcher: macOS-style MRU visual Cmd+Tab switcher for Hyprland.
 * Native C rewrite of the Python/GTK4 version for instant startup. Zero daemon:
 * runs on demand from the Cmd+Tab / Cmd+Shift+Tab / Cmd-release binds.
 *   macos-window-switcher [next|prev|commit|cancel|--dump]
 */
#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <glib-unix.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#define MAXW 256

typedef struct {
    char address[64];
    char cls[256];
    char title[1024];
    char ws_name[128];
    long ws_id;
    long focus;
    int mapped, hidden;
} Win;

static char SOCK[512];
static char LOGP[512];
static int srv_fd = -1;
static Win wins[MAXW];
static int n = 0;
static int sel = 0;
static int done = 0;
static int pending_commit = 0, pending_cancel = 0;
static double last_activity = 0;
static GtkWidget *tiles[MAXW];
static GtkWidget *caption = NULL, *sub = NULL;
static GApplication *gapp = NULL;
static struct timespec t_start;

static double now_s(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}
static double elapsed_ms(void) { return (now_s() - (t_start.tv_sec + t_start.tv_nsec / 1e9)) * 1000.0; }

static void logmsg(const char *msg) {
    FILE *f = fopen(LOGP, "a");
    if (!f) return;
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    fprintf(f, "%02d:%02d:%02d %s\n", tm.tm_hour, tm.tm_min, tm.tm_sec, msg);
    fclose(f);
}

/* ---------------- Unix sockets ---------------- */
static void fill_addr(struct sockaddr_un *a, const char *path) {
    memset(a, 0, sizeof *a);
    a->sun_family = AF_UNIX;
    strncpy(a->sun_path, path, sizeof a->sun_path - 1);
}

static int send_cmd(const char *cmd) {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return 0;
    struct sockaddr_un a; fill_addr(&a, SOCK);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { close(fd); return 0; }
    ssize_t w = write(fd, cmd, strlen(cmd));
    (void)w;
    close(fd);
    return 1;
}

/* returns listening fd, or -1 (another live instance exists / error) */
static int bind_server(void) {
    for (int attempt = 0; attempt < 3; attempt++) {
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        if (fd < 0) return -1;
        struct sockaddr_un a; fill_addr(&a, SOCK);
        if (bind(fd, (struct sockaddr *)&a, sizeof a) == 0) {
            if (listen(fd, 16) == 0) return fd;
            close(fd); return -1;
        }
        close(fd);
        if (errno != EADDRINUSE) return -1;
        if (send_cmd("noop")) return -1;       /* live instance owns it */
        unlink(SOCK);                          /* stale socket */
    }
    return -1;
}

/* ---------------- Hyprland IPC ---------------- */
static char *hypr_socket_path(void) {
    static char p[512];
    const char *rt = getenv("XDG_RUNTIME_DIR");
    if (!rt) return NULL;
    const char *sig = getenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (sig && *sig) {
        snprintf(p, sizeof p, "%s/hypr/%s/.socket.sock", rt, sig);
        if (access(p, F_OK) == 0) return p;
    }
    char base[400]; snprintf(base, sizeof base, "%s/hypr", rt);
    DIR *d = opendir(base);
    if (!d) return NULL;
    struct dirent *e; time_t best = 0; char bestp[512] = "";
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char cand[512]; snprintf(cand, sizeof cand, "%s/%s/.socket.sock", base, e->d_name);
        struct stat st;
        if (stat(cand, &st) == 0 && st.st_mtime >= best) { best = st.st_mtime; strcpy(bestp, cand); }
    }
    closedir(d);
    if (!bestp[0]) return NULL;
    strcpy(p, bestp);
    return p;
}

static char *read_all_fd(int fd) {
    size_t cap = 65536, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    for (;;) {
        if (len + 4096 + 1 > cap) { cap *= 2; char *nb = realloc(buf, cap); if (!nb) { free(buf); return NULL; } buf = nb; }
        ssize_t r = read(fd, buf + len, 4096);
        if (r > 0) { len += r; continue; }
        if (r < 0 && errno == EINTR) continue;
        break;
    }
    buf[len] = 0;
    return buf;
}

static char *hypr_request(const char *cmd) {
    char *sp = hypr_socket_path();
    if (sp) {
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd >= 0) {
            struct sockaddr_un a; fill_addr(&a, sp);
            if (connect(fd, (struct sockaddr *)&a, sizeof a) == 0) {
                if (write(fd, cmd, strlen(cmd)) == (ssize_t)strlen(cmd)) {
                    char *out = read_all_fd(fd);
                    close(fd);
                    if (out && *out) return out;
                    free(out);
                } else close(fd);
            } else close(fd);
        }
    }
    /* fallback: hyprctl */
    char c[256]; snprintf(c, sizeof c, "hyprctl %s 2>/dev/null", cmd);
    FILE *pp = popen(c, "r");
    if (!pp) return NULL;
    char *out = read_all_fd(fileno(pp));
    pclose(pp);
    return out;
}

/* ---------------- Minimal JSON scanner ---------------- */
typedef struct { const char *s; size_t i; } JP;

static void jws(JP *p) { while (p->s[p->i] == ' ' || p->s[p->i] == '\n' || p->s[p->i] == '\t' || p->s[p->i] == '\r') p->i++; }

static void utf8_put(char *out, size_t cap, size_t *o, unsigned cp) {
    char tmp[4]; int k = 0;
    if (cp < 0x80) tmp[k++] = (char)cp;
    else if (cp < 0x800) { tmp[k++] = (char)(0xC0 | (cp >> 6)); tmp[k++] = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { tmp[k++] = (char)(0xE0 | (cp >> 12)); tmp[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); tmp[k++] = (char)(0x80 | (cp & 0x3F)); }
    else { tmp[k++] = (char)(0xF0 | (cp >> 18)); tmp[k++] = (char)(0x80 | ((cp >> 12) & 0x3F)); tmp[k++] = (char)(0x80 | ((cp >> 6) & 0x3F)); tmp[k++] = (char)(0x80 | (cp & 0x3F)); }
    for (int j = 0; j < k; j++) if (*o + 1 < cap) out[(*o)++] = tmp[j];
}

static unsigned hex4(const char *s) {
    unsigned v = 0;
    for (int k = 0; k < 4; k++) {
        char c = s[k]; v <<= 4;
        if (c >= '0' && c <= '9') v |= c - '0';
        else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
        else return 0xFFFD;
    }
    return v;
}

/* parse a JSON string (p at opening quote) into out (may be NULL to skip) */
static int jstring(JP *p, char *out, size_t cap) {
    if (p->s[p->i] != '"') return -1;
    p->i++;
    size_t o = 0;
    while (p->s[p->i] && p->s[p->i] != '"') {
        unsigned char c = (unsigned char)p->s[p->i];
        if (c == '\\') {
            char e = p->s[p->i + 1];
            p->i += 2;
            char r = e;
            switch (e) {
                case 'n': r = '\n'; break; case 't': r = '\t'; break; case 'r': r = '\r'; break;
                case 'b': r = '\b'; break; case 'f': r = '\f'; break;
                case 'u': {
                    unsigned cp = hex4(p->s + p->i); p->i += 4;
                    if (cp >= 0xD800 && cp <= 0xDBFF && p->s[p->i] == '\\' && p->s[p->i + 1] == 'u') {
                        unsigned lo = hex4(p->s + p->i + 2);
                        if (lo >= 0xDC00 && lo <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p->i += 6; }
                    }
                    if (out) utf8_put(out, cap, &o, cp);
                    continue;
                }
                case 0: return -1;
                default: r = e; break;
            }
            if (out && o + 1 < cap) out[o++] = r;
        } else {
            if (out && o + 1 < cap) out[o++] = (char)c;
            p->i++;
        }
    }
    if (p->s[p->i] != '"') return -1;
    p->i++;
    if (out && cap) out[o] = 0;
    return 0;
}

static int jskip(JP *p);

/* iterate object members; cb returns 1 if it consumed the value, 0 if caller should skip */
typedef int (*member_cb)(const char *key, JP *p, void *ud);

static int jobject(JP *p, member_cb cb, void *ud) {
    if (p->s[p->i] != '{') return -1;
    p->i++;
    jws(p);
    if (p->s[p->i] == '}') { p->i++; return 0; }
    for (;;) {
        jws(p);
        char key[128];
        if (jstring(p, key, sizeof key) != 0) return -1;
        jws(p);
        if (p->s[p->i] != ':') return -1;
        p->i++;
        jws(p);
        if (!cb || !cb(key, p, ud)) { if (jskip(p) != 0) return -1; }
        jws(p);
        if (p->s[p->i] == ',') { p->i++; continue; }
        if (p->s[p->i] == '}') { p->i++; return 0; }
        return -1;
    }
}

static int jskip(JP *p) {
    jws(p);
    char c = p->s[p->i];
    if (c == '"') return jstring(p, NULL, 0);
    if (c == '{') return jobject(p, NULL, NULL);
    if (c == '[') {
        p->i++; jws(p);
        if (p->s[p->i] == ']') { p->i++; return 0; }
        for (;;) {
            if (jskip(p) != 0) return -1;
            jws(p);
            if (p->s[p->i] == ',') { p->i++; continue; }
            if (p->s[p->i] == ']') { p->i++; return 0; }
            return -1;
        }
    }
    if (!c) return -1;
    while (p->s[p->i] && !strchr(",]} \n\t\r", p->s[p->i])) p->i++;
    return 0;
}

static long jlong(JP *p) {
    char *end; long v = strtol(p->s + p->i, &end, 10);
    p->i = (size_t)(end - p->s);
    return v;
}
static int jbool(JP *p) {
    int v = p->s[p->i] == 't';
    jskip(p);
    return v;
}

static int ws_member(const char *key, JP *p, void *ud) {
    Win *w = ud;
    if (!strcmp(key, "id")) { w->ws_id = jlong(p); return 1; }
    if (!strcmp(key, "name")) { jstring(p, w->ws_name, sizeof w->ws_name); return 1; }
    return 0;
}

static int client_member(const char *key, JP *p, void *ud) {
    Win *w = ud;
    if (!strcmp(key, "address")) { jstring(p, w->address, sizeof w->address); return 1; }
    if (!strcmp(key, "class")) { jstring(p, w->cls, sizeof w->cls); return 1; }
    if (!strcmp(key, "title")) { jstring(p, w->title, sizeof w->title); return 1; }
    if (!strcmp(key, "focusHistoryID")) { w->focus = jlong(p); return 1; }
    if (!strcmp(key, "mapped")) { w->mapped = jbool(p); return 1; }
    if (!strcmp(key, "hidden")) { w->hidden = jbool(p); return 1; }
    if (!strcmp(key, "workspace")) { jobject(p, ws_member, w); return 1; }
    return 0;
}

static Win all[MAXW * 2];
static int nall = 0;

static int parse_clients(const char *json) {
    nall = 0;
    if (!json) return -1;
    JP p = { json, 0 };
    jws(&p);
    if (p.s[p.i] != '[') return -1;
    p.i++; jws(&p);
    if (p.s[p.i] == ']') return 0;
    for (;;) {
        Win w; memset(&w, 0, sizeof w); w.focus = 9999;
        if (jobject(&p, client_member, &w) != 0) return -1;
        if (nall < MAXW * 2) all[nall++] = w;
        jws(&p);
        if (p.s[p.i] == ',') { p.i++; continue; }
        if (p.s[p.i] == ']') return 0;
        return -1;
    }
}

static void list_windows(void) {
    n = 0;
    char *js = hypr_request("j/clients");
    if (parse_clients(js) != 0) { free(js); return; }
    free(js);
    for (int i = 0; i < nall; i++)
        if (all[i].mapped && !all[i].hidden && all[i].ws_id > 0 && n < MAXW) wins[n++] = all[i];
    /* stable insertion sort by focusHistoryID (ascending = most recently focused first) */
    for (int i = 1; i < n; i++) {
        Win t = wins[i]; int j = i - 1;
        while (j >= 0 && wins[j].focus > t.focus) { wins[j + 1] = wins[j]; j--; }
        wins[j + 1] = t;
    }
}

static char focused_mon[128];
static int mon_member(const char *key, JP *p, void *ud) {
    int *foc = ud;
    if (!strcmp(key, "name")) { jstring(p, focused_mon, sizeof focused_mon); return 1; }
    if (!strcmp(key, "focused")) { *foc = jbool(p); return 1; }
    return 0;
}
static void find_focused_monitor(void) {
    focused_mon[0] = 0;
    char *js = hypr_request("j/monitors");
    if (!js) return;
    JP p = { js, 0 };
    jws(&p);
    if (p.s[p.i] == '[') {
        p.i++; jws(&p);
        char first[128] = "";
        while (p.s[p.i] && p.s[p.i] != ']') {
            int foc = 0; char save[128];
            focused_mon[0] = 0;
            if (jobject(&p, mon_member, &foc) != 0) break;
            strcpy(save, focused_mon);
            if (!first[0]) strcpy(first, save);
            if (foc) { strcpy(focused_mon, save); free(js); return; }
            jws(&p);
            if (p.s[p.i] == ',') { p.i++; jws(&p); }
        }
        strcpy(focused_mon, first);
    }
    free(js);
}

static void focus_window(const char *addr) {
    char cmd[256];
    snprintf(cmd, sizeof cmd, "dispatch focuswindow address:%s", addr);
    char *r = hypr_request(cmd);
    int ok = r && strstr(r, "ok");
    free(r);
    if (!ok) {
        snprintf(cmd, sizeof cmd, "dispatch hl.dsp.focus({ window = \"address:%s\" })", addr);
        r = hypr_request(cmd);
        free(r);
    }
}

/* ---------------- Icon lookup with mtime cache ---------------- */
#define MAXICON 4096
typedef struct { char key[256]; char icon[512]; } IconEnt;
static IconEnt ic[MAXICON];
static int nic = 0;

static void ic_add(const char *key, const char *icon) {
    char lk[256]; size_t i = 0;
    for (; key[i] && i < sizeof lk - 1; i++) lk[i] = (char)g_ascii_tolower((unsigned char)key[i]);
    lk[i] = 0;
    for (int k = 0; k < nic; k++) if (!strcmp(ic[k].key, lk)) return; /* setdefault */
    if (nic >= MAXICON) return;
    strcpy(ic[nic].key, lk);
    strncpy(ic[nic].icon, icon, sizeof ic[nic].icon - 1);
    ic[nic].icon[sizeof ic[nic].icon - 1] = 0;
    nic++;
}

static long dir_mtime(const char *d) { struct stat st; return stat(d, &st) == 0 ? (long)st.st_mtime : 0; }

static void scan_desktop_dir(const char *d) {
    DIR *dp = opendir(d);
    if (!dp) return;
    struct dirent *e;
    while ((e = readdir(dp))) {
        size_t L = strlen(e->d_name);
        if (L < 9 || strcmp(e->d_name + L - 8, ".desktop")) continue;
        char path[1024]; snprintf(path, sizeof path, "%s/%s", d, e->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char line[2048], icon[512] = "", wm[256] = "";
        int in_entry = 0;
        while (fgets(line, sizeof line, f)) {
            char *s = line;
            while (*s == ' ' || *s == '\t') s++;
            size_t l = strlen(s);
            while (l && (s[l-1] == '\n' || s[l-1] == '\r' || s[l-1] == ' ' || s[l-1] == '\t')) s[--l] = 0;
            if (*s == '[') { in_entry = !strcmp(s, "[Desktop Entry]"); continue; }
            if (!in_entry) continue;
            if (!strncmp(s, "Icon=", 5) && !icon[0]) { char *v = s + 5; while (*v == ' ') v++; strncpy(icon, v, sizeof icon - 1); }
            else if (!strncmp(s, "StartupWMClass=", 15) && !wm[0]) { char *v = s + 15; while (*v == ' ') v++; strncpy(wm, v, sizeof wm - 1); }
        }
        fclose(f);
        if (!icon[0] || strchr(icon, '\t')) continue;
        char base[256]; strncpy(base, e->d_name, sizeof base - 1); base[sizeof base - 1] = 0;
        base[L - 8] = 0;
        ic_add(base, icon);
        if (wm[0]) ic_add(wm, icon);
    }
    closedir(dp);
}

static int cache_loaded_from_file = 0;

static void load_icons(void) {
    const char *home = getenv("HOME"); if (!home) home = "";
    char d1[512], d3[512], cache[512], cachedir[512];
    snprintf(d1, sizeof d1, "%s/.local/share/applications", home);
    const char *d2 = "/usr/local/share/applications";
    snprintf(d3, sizeof d3, "/usr/share/applications");
    const char *cd = getenv("XDG_CACHE_HOME");
    if (cd && *cd) snprintf(cachedir, sizeof cachedir, "%s", cd);
    else snprintf(cachedir, sizeof cachedir, "%s/.cache", home);
    snprintf(cache, sizeof cache, "%s/macos-window-switcher-icons.tsv", cachedir);
    long m1 = dir_mtime(d1), m2 = dir_mtime(d2), m3 = dir_mtime(d3);
    nic = 0;
    FILE *f = fopen(cache, "r");
    if (f) {
        char line[2048];
        long a = -1, b = -1, c = -1;
        if (fgets(line, sizeof line, f) && sscanf(line, "#mtime %ld %ld %ld", &a, &b, &c) == 3 && a == m1 && b == m2 && c == m3) {
            while (fgets(line, sizeof line, f) && nic < MAXICON) {
                size_t l = strlen(line);
                while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
                char *tab = strchr(line, '\t');
                if (!tab) continue;
                *tab = 0;
                strncpy(ic[nic].key, line, sizeof ic[nic].key - 1); ic[nic].key[sizeof ic[nic].key - 1] = 0;
                strncpy(ic[nic].icon, tab + 1, sizeof ic[nic].icon - 1); ic[nic].icon[sizeof ic[nic].icon - 1] = 0;
                nic++;
            }
            cache_loaded_from_file = 1;
        }
        fclose(f);
        if (cache_loaded_from_file) return;
    }
    nic = 0;
    scan_desktop_dir(d1);
    scan_desktop_dir(d2);
    scan_desktop_dir(d3);
    mkdir(cachedir, 0755);
    char tmp[560]; snprintf(tmp, sizeof tmp, "%s.tmp.%d", cache, (int)getpid());
    f = fopen(tmp, "w");
    if (f) {
        fprintf(f, "#mtime %ld %ld %ld\n", m1, m2, m3);
        for (int k = 0; k < nic; k++) fprintf(f, "%s\t%s\n", ic[k].key, ic[k].icon);
        fclose(f);
        if (rename(tmp, cache) != 0) unlink(tmp);
    }
}

static const char *ic_find(const char *cls) {
    char c[256]; size_t i = 0;
    for (; cls && cls[i] && i < sizeof c - 1; i++) c[i] = (char)g_ascii_tolower((unsigned char)cls[i]);
    c[i] = 0;
    for (int k = 0; k < nic; k++) if (!strcmp(ic[k].key, c)) return ic[k].icon;
    char h[256]; strcpy(h, c);
    for (char *q = h; *q; q++) if (*q == ' ') *q = '-';
    for (int k = 0; k < nic; k++) if (!strcmp(ic[k].key, h)) return ic[k].icon;
    return NULL;
}

static char resolved[MAXW][512];

static GtkWidget *make_icon(const char *cls, int idx) {
    GtkIconTheme *theme = gtk_icon_theme_get_for_display(gdk_display_get_default());
    GtkWidget *img = NULL;
    const char *name = ic_find(cls);
    if (name) {
        if (name[0] == '/' && access(name, F_OK) == 0) { img = gtk_image_new_from_file(name); strcpy(resolved[idx], name); }
        else if (gtk_icon_theme_has_icon(theme, name)) { img = gtk_image_new_from_icon_name(name); strcpy(resolved[idx], name); }
    }
    if (!img && cls) {
        char low[256], hy[256]; size_t i = 0;
        for (; cls[i] && i < sizeof low - 1; i++) low[i] = (char)g_ascii_tolower((unsigned char)cls[i]);
        low[i] = 0; strcpy(hy, low);
        for (char *q = hy; *q; q++) if (*q == ' ') *q = '-';
        const char *cands[3] = { cls, low, hy };
        for (int k = 0; k < 3 && !img; k++)
            if (cands[k][0] && gtk_icon_theme_has_icon(theme, cands[k])) { img = gtk_image_new_from_icon_name(cands[k]); strcpy(resolved[idx], cands[k]); }
    }
    if (!img) { img = gtk_image_new_from_icon_name("application-x-executable"); strcpy(resolved[idx], "application-x-executable"); }
    gtk_image_set_pixel_size(GTK_IMAGE(img), 72);
    return img;
}

/* ---------------- Switcher state ---------------- */
static void finish(int commit) {
    if (done) return;
    done = 1;
    unlink(SOCK);
    char buf[256];
    if (commit && n > 0) {
        focus_window(wins[sel].address);
        snprintf(buf, sizeof buf, "commit -> %s %s", wins[sel].cls, wins[sel].address);
        logmsg(buf);
    } else logmsg("cancel");
    if (gapp) g_application_quit(gapp);
}

static void apply_cmd(const char *data) {
    if (n <= 0) return;
    last_activity = now_s();
    if (!strcmp(data, "next")) sel = (sel + 1) % n;
    else if (!strcmp(data, "prev")) sel = (sel - 1 + n) % n;
    else if (!strcmp(data, "commit")) { if (caption) finish(1); else pending_commit = 1; }
    else if (!strcmp(data, "cancel")) { if (caption) finish(0); else pending_cancel = 1; }
}

static void refresh(void) {
    if (!caption || n <= 0) return;
    for (int i = 0; i < n; i++) {
        if (i == sel) gtk_widget_add_css_class(tiles[i], "sel");
        else gtk_widget_remove_css_class(tiles[i], "sel");
    }
    Win *w = &wins[sel];
    gtk_label_set_text(GTK_LABEL(caption), w->title[0] ? w->title : w->cls);
    char s[512]; snprintf(s, sizeof s, "%s   \xc2\xb7   Workspace %s", w->cls, w->ws_name);
    gtk_label_set_text(GTK_LABEL(sub), s);
}

/* drain queued commands; returns 1 if commit/cancel arrived */
static int drain_pending(void) {
    if (srv_fd < 0) return 0;
    for (;;) {
        int c = accept4(srv_fd, NULL, NULL, SOCK_CLOEXEC);
        if (c < 0) break;
        char b[64]; ssize_t r = read(c, b, sizeof b - 1);
        close(c);
        if (r <= 0) continue;
        b[r] = 0;
        char *s = g_strstrip(b);
        int had_ui = caption != NULL;
        apply_cmd(s);
        if (!had_ui && (pending_commit || pending_cancel)) return 1;
        if (had_ui) refresh();
    }
    return pending_commit || pending_cancel;
}

static gboolean on_sock(gint fd, GIOCondition cond, gpointer ud) {
    (void)fd; (void)cond; (void)ud;
    drain_pending();
    return G_SOURCE_CONTINUE;
}

static gboolean watchdog(gpointer ud) {
    (void)ud;
    if (now_s() - last_activity > 20) { finish(0); return G_SOURCE_REMOVE; }
    return G_SOURCE_CONTINUE;
}

static void on_click(GtkGestureClick *g, int npress, double x, double y, gpointer ud) {
    (void)g; (void)npress; (void)x; (void)y;
    sel = GPOINTER_TO_INT(ud);
    finish(1);
}

static gboolean on_key(GtkEventControllerKey *ctl, guint keyval, guint keycode, GdkModifierType mods, gpointer ud) {
    (void)ctl; (void)keycode; (void)ud;
    last_activity = now_s();
    if (keyval == GDK_KEY_Escape) { finish(0); return TRUE; }
    if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) { finish(1); return TRUE; }
    if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab || keyval == GDK_KEY_Right) {
        int back = keyval == GDK_KEY_ISO_Left_Tab || (mods & GDK_SHIFT_MASK);
        sel = back ? (sel - 1 + n) % n : (sel + 1) % n;
        refresh();
        return TRUE;
    }
    if (keyval == GDK_KEY_Left) { sel = (sel - 1 + n) % n; refresh(); return TRUE; }
    return FALSE;
}

static void on_key_release(GtkEventControllerKey *ctl, guint keyval, guint keycode, GdkModifierType mods, gpointer ud) {
    (void)ctl; (void)keycode; (void)mods; (void)ud;
    if (keyval == GDK_KEY_Super_L || keyval == GDK_KEY_Super_R || keyval == GDK_KEY_Meta_L ||
        keyval == GDK_KEY_Meta_R || keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R)
        finish(1);
}

static const char *CSS =
    "window.switcher { background: transparent; }\n"
    ".panel { background: rgba(32,32,34,0.94); border-radius: 22px; padding: 18px 22px 14px 22px; }\n"
    ".tile { border-radius: 16px; padding: 10px 8px 6px 8px; }\n"
    ".tile.sel { background: rgba(255,255,255,0.20); }\n"
    ".tile .name { color: #f2f2f2; font-size: 13px; }\n"
    ".caption { color: #ffffff; font-size: 15px; font-weight: 600; margin-top: 10px; }\n"
    ".sub { color: #b8b8bc; font-size: 12px; }\n";

static void on_activate(GtkApplication *app, gpointer ud) {
    (void)ud;
    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_string(prov, CSS);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(prov),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    GtkWidget *win = gtk_application_window_new(app);
    gtk_widget_add_css_class(win, "switcher");
    gtk_layer_init_for_window(GTK_WINDOW(win));
    gtk_layer_set_namespace(GTK_WINDOW(win), "macos-window-switcher");
    gtk_layer_set_layer(GTK_WINDOW(win), GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_keyboard_mode(GTK_WINDOW(win), GTK_LAYER_SHELL_KEYBOARD_MODE_EXCLUSIVE);
    find_focused_monitor();
    if (focused_mon[0]) {
        GListModel *ml = gdk_display_get_monitors(gdk_display_get_default());
        guint cnt = g_list_model_get_n_items(ml);
        for (guint i = 0; i < cnt; i++) {
            GdkMonitor *gm = g_list_model_get_item(ml, i);
            const char *conn = gdk_monitor_get_connector(gm);
            if (conn && !strcmp(conn, focused_mon)) gtk_layer_set_monitor(GTK_WINDOW(win), gm);
            g_object_unref(gm);
        }
    }
    load_icons();

    GtkWidget *panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(panel, "panel");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(row, GTK_ALIGN_CENTER);
    for (int i = 0; i < n; i++) {
        GtkWidget *tile = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_widget_add_css_class(tile, "tile");
        gtk_box_append(GTK_BOX(tile), make_icon(wins[i].cls, i));
        const char *nm = wins[i].cls;
        char *disp = NULL;
        if (!strcmp(nm, "Google-chrome")) nm = "Chrome";
        GtkWidget *name = gtk_label_new(disp ? disp : nm);
        gtk_widget_add_css_class(name, "name");
        gtk_label_set_ellipsize(GTK_LABEL(name), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(name), 12);
        gtk_box_append(GTK_BOX(tile), name);
        GtkGesture *click = gtk_gesture_click_new();
        g_signal_connect(click, "pressed", G_CALLBACK(on_click), GINT_TO_POINTER(i));
        gtk_widget_add_controller(tile, GTK_EVENT_CONTROLLER(click));
        tiles[i] = tile;
        gtk_box_append(GTK_BOX(row), tile);
    }
    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_scrolled_window_set_max_content_width(GTK_SCROLLED_WINDOW(scroller), 1400);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), row);
    caption = gtk_label_new("");
    gtk_widget_add_css_class(caption, "caption");
    gtk_label_set_ellipsize(GTK_LABEL(caption), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(caption), 70);
    sub = gtk_label_new("");
    gtk_widget_add_css_class(sub, "sub");
    gtk_box_append(GTK_BOX(panel), scroller);
    gtk_box_append(GTK_BOX(panel), caption);
    gtk_box_append(GTK_BOX(panel), sub);
    gtk_window_set_child(GTK_WINDOW(win), panel);

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), NULL);
    g_signal_connect(keys, "key-released", G_CALLBACK(on_key_release), NULL);
    gtk_widget_add_controller(win, keys);
    refresh();

    /* Quick-flick: if Cmd was already released during startup, switch without showing the overlay. */
    if (drain_pending() || pending_commit || pending_cancel) {
        finish(pending_commit && !pending_cancel);
        return;
    }
    gtk_window_present(GTK_WINDOW(win));
    char b[128]; snprintf(b, sizeof b, "shown after %.1f ms (%d windows)", elapsed_ms(), n);
    logmsg(b);
}

static void cleanup(void) {
    if (srv_fd >= 0) unlink(SOCK);
}

static int dump(void) {
    list_windows();
    double t1 = elapsed_ms();
    gtk_init();
    load_icons();
    double t2 = elapsed_ms();
    printf("windows: %d (parsed %d clients), list %.2f ms, icons %.2f ms (cache %s)\n",
           n, nall, t1, t2 - t1, cache_loaded_from_file ? "hit" : "rebuilt");
    for (int i = 0; i < n; i++) {
        GtkWidget *img = make_icon(wins[i].cls, i);
        (void)img;
        printf("%2d focus=%ld ws=%ld(%s) addr=%s class=%s icon=%s title=%s\n", i, wins[i].focus,
               wins[i].ws_id, wins[i].ws_name, wins[i].address, wins[i].cls, resolved[i], wins[i].title);
    }
    find_focused_monitor();
    printf("focused monitor: %s\n", focused_mon);
    printf("total %.2f ms\n", elapsed_ms());
    return 0;
}

int main(int argc, char **argv) {
    clock_gettime(CLOCK_MONOTONIC, &t_start);
    signal(SIGPIPE, SIG_IGN);
    const char *rt = getenv("XDG_RUNTIME_DIR");
    char rtb[64];
    if (!rt || !*rt) { snprintf(rtb, sizeof rtb, "/run/user/%d", (int)getuid()); rt = rtb; }
    snprintf(SOCK, sizeof SOCK, "%s/macos-window-switcher.sock", rt);
    snprintf(LOGP, sizeof LOGP, "%s/macos-window-switcher.log", rt);
    const char *cmd = argc > 1 ? argv[1] : "next";

    if (!strcmp(cmd, "--dump")) return dump();
    if (!strcmp(cmd, "commit") || !strcmp(cmd, "cancel")) {
        if (access(SOCK, F_OK) == 0) send_cmd(cmd);
        return 0;
    }
    if (strcmp(cmd, "next") && strcmp(cmd, "prev")) {
        printf("usage: macos-window-switcher [next|prev|commit|cancel|--dump]\n");
        return 0;
    }
    if (access(SOCK, F_OK) == 0 && send_cmd(cmd)) return 0;

    /* New instance: own the socket immediately, before any GTK work. */
    srv_fd = bind_server();
    if (srv_fd < 0) {
        /* lost the race to another starting instance: forward to it */
        for (int k = 0; k < 20 && !send_cmd(cmd); k++) g_usleep(2000);
        return 0;
    }
    atexit(cleanup);

    list_windows();
    if (n == 0) { unlink(SOCK); srv_fd = -1; return 0; }
    sel = !strcmp(cmd, "next") ? (1 % n) : (n - 1);
    last_activity = now_s();
    drain_pending();
    if (pending_commit || pending_cancel) {
        /* Quick flick: Cmd already released during startup. Switch without any GTK work or overlay. */
        done = 1;
        unlink(SOCK); srv_fd = -1;
        if (pending_commit && !pending_cancel) {
            focus_window(wins[sel].address);
            char b[256]; snprintf(b, sizeof b, "commit -> %s %s (quick flick, %.1f ms)", wins[sel].cls, wins[sel].address, elapsed_ms());
            logmsg(b);
        } else logmsg("cancel (quick flick)");
        return 0;
    }

    GtkApplication *app = gtk_application_new(NULL, G_APPLICATION_NON_UNIQUE);
    gapp = G_APPLICATION(app);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    g_unix_fd_add(srv_fd, G_IO_IN, on_sock, NULL);
    g_timeout_add_seconds(1, watchdog, NULL);
    g_application_run(gapp, 0, NULL);
    unlink(SOCK);
    srv_fd = -1;
    g_object_unref(app);
    return 0;
}
