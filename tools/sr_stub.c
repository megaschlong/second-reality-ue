/*
 * Minimal static Linux x86_64 self-extracting ELF launcher stub.
 * Streams an appended .tar.gz payload into a unique per-run temporary
 * directory on an executable filesystem, runs `.launch`, and ALWAYS
 * removes all extracted files automatically when finished (including on
 * errors and SIGINT/SIGTERM/SIGHUP/SIGQUIT).
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define FOOTER_MAGIC "SRBIN_PAYLOAD_V1"
#define FOOTER_SIZE  48
#define MIN_FREE_BYTES (1200ULL * 1024ULL * 1024ULL)

struct Footer {
    char magic[16];
    uint64_t offset;
    uint64_t size;
    char build_id[16];
};

static volatile sig_atomic_t g_child_pid = 0;
static volatile sig_atomic_t g_caught_sig = 0;

static void on_signal(int sig) {
    g_caught_sig = sig;
    pid_t pid = (pid_t)g_child_pid;
    if (pid > 0) {
        kill(-pid, sig);
        kill(pid, sig);
    }
}

static void install_signal_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; /* no SA_RESTART so waitpid/read return EINTR cleanly */
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP,  &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);
}

static int mkdir_p(const char *path) {
    char tmp[4096];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return -1;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
    return 0;
}

static int check_exec_dir(const char *path, int require_space) {
    if (mkdir_p(path) != 0) return 0;
    struct statvfs sv;
    if (statvfs(path, &sv) != 0) return 0;
    if ((sv.f_flag & ST_NOEXEC) != 0) return 0;
    if (require_space) {
        uint64_t avail = (uint64_t)sv.f_bavail * (uint64_t)sv.f_frsize;
        if (avail < MIN_FREE_BYTES) return 0;
    }
    return 1;
}

static int run_rm_rf(const char *dir) {
    if (!dir || dir[0] != '/' || strcmp(dir, "/") == 0) return -1;
    /* Block signals briefly while spawning rm -rf so cleanup always completes */
    sigset_t blk, old;
    sigemptyset(&blk);
    sigaddset(&blk, SIGINT);
    sigaddset(&blk, SIGTERM);
    sigaddset(&blk, SIGHUP);
    sigaddset(&blk, SIGQUIT);
    sigprocmask(SIG_BLOCK, &blk, &old);

    pid_t pid = fork();
    if (pid < 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        return -1;
    }
    if (pid == 0) {
        sigprocmask(SIG_SETMASK, &old, NULL);
        execlp("rm", "rm", "-rf", dir, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    sigprocmask(SIG_SETMASK, &old, NULL);
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

static void clean_stale_dirs_in(const char *base) {
    DIR *d = opendir(base);
    if (!d) return;
    struct dirent *ent;
    char full[4352];
    while ((ent = readdir(d)) != NULL) {
        if (strncmp(ent->d_name, ".sr-", 4) == 0) {
            int n = snprintf(full, sizeof(full), "%s/%s", base, ent->d_name);
            if (n > 0 && (size_t)n < sizeof(full)) {
                run_rm_rf(full);
            }
        }
    }
    closedir(d);
}

static void dump_log_tail(const char *log_path) {
    int lfd = open(log_path, O_RDONLY);
    if (lfd < 0) return;
    struct stat st;
    if (fstat(lfd, &st) == 0 && st.st_size > 0) {
        off_t start = st.st_size > 4096 ? st.st_size - 4096 : 0;
        if (lseek(lfd, start, SEEK_SET) >= 0) {
            char buf[4097];
            ssize_t n = read(lfd, buf, sizeof(buf) - 1);
            if (n > 0) {
                buf[n] = '\0';
                fprintf(stderr, "--- log tail ---\n%s\n", buf);
            }
        }
    }
    close(lfd);
}

static int extract_payload(int self_fd, uint64_t offset, uint64_t size, const char *dest_dir) {
    int pipefd[2];
    if (pipe(pipefd) != 0) {
        perror("pipe");
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (pid == 0) {
        setpgid(0, 0);
        close(pipefd[1]);
        if (dup2(pipefd[0], STDIN_FILENO) < 0) _exit(126);
        close(pipefd[0]);
        execlp("tar", "tar", "-xzf", "-", "-C", dest_dir, (char *)NULL);
        _exit(127);
    }

    setpgid(pid, pid);
    g_child_pid = pid;
    close(pipefd[0]);

    if (lseek(self_fd, (off_t)offset, SEEK_SET) < 0) {
        perror("lseek");
        close(pipefd[1]);
        kill(-pid, SIGTERM);
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
        g_child_pid = 0;
        return -1;
    }

    unsigned char buf[65536];
    uint64_t remaining = size;
    while (remaining > 0) {
        if (g_caught_sig) {
            close(pipefd[1]);
            kill(-pid, SIGTERM);
            while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
            g_child_pid = 0;
            return -1;
        }
        size_t chunk = remaining > sizeof(buf) ? sizeof(buf) : (size_t)remaining;
        ssize_t nread = read(self_fd, buf, chunk);
        if (nread <= 0) {
            if (nread < 0 && errno == EINTR) continue;
            fprintf(stderr, "Unexpected EOF reading embedded payload.\n");
            close(pipefd[1]);
            kill(-pid, SIGTERM);
            while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
            g_child_pid = 0;
            return -1;
        }
        size_t off = 0;
        while (off < (size_t)nread) {
            if (g_caught_sig) {
                close(pipefd[1]);
                kill(-pid, SIGTERM);
                while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
                g_child_pid = 0;
                return -1;
            }
            ssize_t nwr = write(pipefd[1], buf + off, (size_t)nread - off);
            if (nwr < 0) {
                if (errno == EINTR) continue;
                fprintf(stderr, "Failed writing payload to tar.\n");
                close(pipefd[1]);
                kill(-pid, SIGTERM);
                while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {}
                g_child_pid = 0;
                return -1;
            }
            off += (size_t)nwr;
        }
        remaining -= (uint64_t)nread;
    }

    close(pipefd[1]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    g_child_pid = 0;

    if (g_caught_sig) return -1;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Extraction failed (tar exit %d). Ensure 'tar' and 'gzip' are installed.\n",
                WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        return -1;
    }
    return 0;
}

static int wait_for_child(pid_t cpid, int *out_status) {
    int status = 0;
    int sent_kill_after_sig = 0;
    struct timespec sig_start = {0, 0};

    for (;;) {
        int flags = g_caught_sig ? WNOHANG : 0;
        pid_t r = waitpid(cpid, &status, flags);
        if (r == cpid) {
            *out_status = status;
            return 0;
        }
        if (r < 0) {
            if (errno == EINTR) {
                if (g_caught_sig && sig_start.tv_sec == 0) {
                    clock_gettime(CLOCK_MONOTONIC, &sig_start);
                }
                continue;
            }
            return -1;
        }
        /* r == 0 (WNOHANG after signal caught): give child up to 3s to shut down cleanly, then SIGKILL */
        if (sig_start.tv_sec == 0) {
            clock_gettime(CLOCK_MONOTONIC, &sig_start);
        }
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        double elapsed = (double)(now.tv_sec - sig_start.tv_sec)
                       + (double)(now.tv_nsec - sig_start.tv_nsec) * 1e-9;
        if (elapsed >= 3.0 && !sent_kill_after_sig) {
            kill(-cpid, SIGKILL);
            kill(cpid, SIGKILL);
            sent_kill_after_sig = 1;
        }
        struct timespec slp = {0, 50000000L}; /* 50ms */
        nanosleep(&slp, NULL);
    }
}

int main(int argc, char **argv) {
    install_signal_handlers();

    int fd = open("/proc/self/exe", O_RDONLY);
    if (fd < 0) {
        perror("open /proc/self/exe");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size < FOOTER_SIZE) {
        fprintf(stderr, "Corrupt executable.\n");
        close(fd);
        return 1;
    }

    struct Footer ft;
    if (lseek(fd, st.st_size - FOOTER_SIZE, SEEK_SET) < 0 ||
        read(fd, &ft, FOOTER_SIZE) != FOOTER_SIZE) {
        fprintf(stderr, "Failed reading footer.\n");
        close(fd);
        return 1;
    }

    if (memcmp(ft.magic, FOOTER_MAGIC, 16) != 0 ||
        ft.offset + ft.size + FOOTER_SIZE != (uint64_t)st.st_size) {
        fprintf(stderr, "Invalid embedded payload header.\n");
        close(fd);
        return 1;
    }

    const char *xdg = getenv("XDG_CACHE_HOME");
    const char *home = getenv("HOME");
    char candidates[4][4096];
    int ncand = 0;
    if (xdg && xdg[0] == '/') {
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s", xdg);
    }
    if (home && home[0] == '/') {
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s/.cache", home);
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s/.local/share", home);
    }
    snprintf(candidates[ncand++], sizeof(candidates[0]), "/tmp");

    if (argc >= 2 && strcmp(argv[1], "--clean") == 0) {
        for (int i = 0; i < ncand; i++) {
            clean_stale_dirs_in(candidates[i]);
        }
        printf("Cleaned.\n");
        close(fd);
        return 0;
    }

    char base_dir[4096] = {0};
    for (int pass = 0; pass < 2 && base_dir[0] == '\0'; pass++) {
        int require_space = (pass == 0);
        for (int i = 0; i < ncand; i++) {
            if (check_exec_dir(candidates[i], require_space)) {
                snprintf(base_dir, sizeof(base_dir), "%s", candidates[i]);
                break;
            }
        }
    }
    if (base_dir[0] == '\0') {
        fprintf(stderr, "No writable executable directory found.\n");
        close(fd);
        return 1;
    }

    char work_dir[4200];
    snprintf(work_dir, sizeof(work_dir), "%s/.sr-XXXXXX", base_dir);
    if (!mkdtemp(work_dir)) {
        perror("mkdtemp");
        close(fd);
        return 1;
    }

    fprintf(stderr, "Preparing...\n");
    if (extract_payload(fd, ft.offset, ft.size, work_dir) != 0) {
        close(fd);
        run_rm_rf(work_dir);
        return g_caught_sig ? (128 + (int)g_caught_sig) : 1;
    }
    close(fd);

    char launch_path[4260];
    char log_path[4260];
    snprintf(launch_path, sizeof(launch_path), "%s/.launch", work_dir);
    snprintf(log_path, sizeof(log_path), "%s/.run.log", work_dir);
    chmod(launch_path, 0755);

    char **new_argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    if (!new_argv) {
        run_rm_rf(work_dir);
        return 1;
    }
    new_argv[0] = launch_path;
    for (int i = 1; i < argc; i++) {
        new_argv[i] = argv[i];
    }
    new_argv[argc] = NULL;

    pid_t cpid = fork();
    if (cpid < 0) {
        perror("fork");
        free(new_argv);
        run_rm_rf(work_dir);
        return 1;
    }
    if (cpid == 0) {
        setpgid(0, 0);
        execv(launch_path, new_argv);
        perror("execv");
        _exit(127);
    }

    setpgid(cpid, cpid);
    g_child_pid = cpid;

    int status = 0;
    wait_for_child(cpid, &status);
    g_child_pid = 0;
    free(new_argv);

    int exit_code = 0;
    if (g_caught_sig) {
        exit_code = 128 + (int)g_caught_sig;
    } else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        exit_code = WEXITSTATUS(status);
        fprintf(stderr, "Exited with code %d\n", exit_code);
        const char *dbg = getenv("SR_DEBUG");
        if (!dbg || strcmp(dbg, "1") != 0) {
            dump_log_tail(log_path);
        }
    } else if (WIFSIGNALED(status)) {
        exit_code = 128 + WTERMSIG(status);
    }

    /* Always automatically clean up all extracted files before exiting! */
    run_rm_rf(work_dir);
    return exit_code;
}
