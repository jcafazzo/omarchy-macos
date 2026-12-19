/* macos-window-switcher: tiny on-demand dispatcher (no GTK linked).
 * commit/cancel run on EVERY Cmd release, so they must be near-instant: this
 * binary only talks to the overlay's Unix socket, and execs the GTK UI binary
 * (~/.local/share/macos-window-switcher/macos-window-switcher-ui) only when a
 * new overlay actually has to be opened. No daemon.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

int main(int argc, char **argv) {
    const char *cmd = argc > 1 ? argv[1] : "next";
    const char *home = getenv("HOME");
    char ui[512];
    snprintf(ui, sizeof ui, "%s/.local/share/macos-window-switcher/macos-window-switcher-ui", home ? home : "");
    if (!strcmp(cmd, "--dump")) { execl(ui, ui, "--dump", (char *)0); perror(ui); return 1; }

    int is_cc = !strcmp(cmd, "commit") || !strcmp(cmd, "cancel");
    int is_np = !strcmp(cmd, "next") || !strcmp(cmd, "prev");
    if (!is_cc && !is_np) { printf("usage: macos-window-switcher [next|prev|commit|cancel|--dump]\n"); return 0; }

    const char *rt = getenv("XDG_RUNTIME_DIR");
    char sock[256];
    snprintf(sock, sizeof sock, "%s/macos-window-switcher.sock", rt && *rt ? rt : "/run/user/1000");
    if (access(sock, F_OK) == 0) {
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (fd >= 0) {
            struct sockaddr_un a;
            memset(&a, 0, sizeof a);
            a.sun_family = AF_UNIX;
            snprintf(a.sun_path, sizeof a.sun_path, "%s", sock);
            if (connect(fd, (struct sockaddr *)&a, sizeof a) == 0) {
                ssize_t w = write(fd, cmd, strlen(cmd)); (void)w;
                close(fd);
                return 0;
            }
            close(fd);
        }
        if (is_cc) return 0;          /* stale socket, nothing to commit */
    } else if (is_cc) return 0;       /* no overlay open */
    execl(ui, ui, cmd, (char *)0);
    perror(ui);
    return 1;
}
