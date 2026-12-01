/*
 * Minimal static Linux x86_64 self-extracting ELF launcher stub.
 * Streams an appended .tar.gz payload straight into `tar -xz` inside a
 * per-build cache directory and executes `.launch` with zero spoiler strings.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define FOOTER_MAGIC "SRBIN_PAYLOAD_V1"
#define FOOTER_SIZE  48

struct Footer {
    char magic[16];
    uint64_t offset;
    uint64_t size;
    char build_id[16];
};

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

static int is_exec_dir(const char *path) {
    if (mkdir_p(path) != 0) return 0;
    struct statvfs sv;
    if (statvfs(path, &sv) != 0) return 0;
    return (sv.f_flag & ST_NOEXEC) == 0;
}

static int run_rm_rf(const char *dir) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execlp("rm", "rm", "-rf", dir, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

static int extract_payload(int self_fd, uint64_t offset, uint64_t size, const char *dest_dir) {
    if (mkdir_p(dest_dir) != 0) {
        fprintf(stderr, "Failed to create cache directory: %s\n", dest_dir);
        return -1;
    }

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
        close(pipefd[1]);
        if (dup2(pipefd[0], STDIN_FILENO) < 0) _exit(126);
        close(pipefd[0]);
        execlp("tar", "tar", "-xzf", "-", "-C", dest_dir, (char *)NULL);
        _exit(127);
    }

    close(pipefd[0]);
    if (lseek(self_fd, (off_t)offset, SEEK_SET) < 0) {
        perror("lseek");
        close(pipefd[1]);
        waitpid(pid, NULL, 0);
        return -1;
    }

    unsigned char buf[65536];
    uint64_t remaining = size;
    while (remaining > 0) {
        size_t chunk = remaining > sizeof(buf) ? sizeof(buf) : (size_t)remaining;
        ssize_t nread = read(self_fd, buf, chunk);
        if (nread <= 0) {
            if (nread < 0 && errno == EINTR) continue;
            fprintf(stderr, "Unexpected EOF reading embedded payload.\n");
            close(pipefd[1]);
            waitpid(pid, NULL, 0);
            return -1;
        }
        size_t off = 0;
        while (off < (size_t)nread) {
            ssize_t nwr = write(pipefd[1], buf + off, (size_t)nread - off);
            if (nwr < 0) {
                if (errno == EINTR) continue;
                fprintf(stderr, "Failed writing payload to tar.\n");
                close(pipefd[1]);
                waitpid(pid, NULL, 0);
                return -1;
            }
            off += (size_t)nwr;
        }
        remaining -= (uint64_t)nread;
    }

    close(pipefd[1]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Extraction failed (tar exit %d). Ensure 'tar' and 'gzip' are installed.\n",
                WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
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

    char id_str[17];
    memcpy(id_str, ft.build_id, 16);
    id_str[16] = '\0';

    char cache_dir[4096] = {0};
    const char *xdg = getenv("XDG_CACHE_HOME");
    const char *home = getenv("HOME");
    char candidates[4][4096];
    int ncand = 0;
    if (xdg && xdg[0] == '/') {
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s/.sr-%s", xdg, id_str);
    }
    if (home && home[0] == '/') {
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s/.cache/.sr-%s", home, id_str);
        snprintf(candidates[ncand++], sizeof(candidates[0]), "%s/.local/share/.sr-%s", home, id_str);
    }
    snprintf(candidates[ncand++], sizeof(candidates[0]), "/tmp/.sr-%u-%s", (unsigned)getuid(), id_str);

    for (int i = 0; i < ncand; i++) {
        if (is_exec_dir(candidates[i])) {
            snprintf(cache_dir, sizeof(cache_dir), "%s", candidates[i]);
            break;
        }
    }
    if (cache_dir[0] == '\0') {
        snprintf(cache_dir, sizeof(cache_dir), "%s", candidates[0]);
    }

    if (argc >= 2 && strcmp(argv[1], "--clean") == 0) {
        run_rm_rf(cache_dir);
        printf("Cleaned cache.\n");
        close(fd);
        return 0;
    }

    char ready_path[4200];
    char launch_path[4200];
    snprintf(ready_path, sizeof(ready_path), "%s/.ready", cache_dir);
    snprintf(launch_path, sizeof(launch_path), "%s/.launch", cache_dir);

    struct stat rst;
    if (stat(ready_path, &rst) != 0 || stat(launch_path, &rst) != 0) {
        fprintf(stderr, "Preparing...\n");
        run_rm_rf(cache_dir);
        if (extract_payload(fd, ft.offset, ft.size, cache_dir) != 0) {
            run_rm_rf(cache_dir);
            close(fd);
            return 1;
        }
        int rfd = open(ready_path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
        if (rfd >= 0) close(rfd);
    }

    close(fd);
    chmod(launch_path, 0755);

    char **new_argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    if (!new_argv) return 1;
    new_argv[0] = launch_path;
    for (int i = 1; i < argc; i++) {
        new_argv[i] = argv[i];
    }
    new_argv[argc] = NULL;

    pid_t cpid = fork();
    if (cpid < 0) {
        perror("fork");
        free(new_argv);
        return 1;
    }
    if (cpid == 0) {
        execv(launch_path, new_argv);
        perror("execv");
        _exit(127);
    }

    int status = 0;
    waitpid(cpid, &status, 0);
    free(new_argv);

    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Exited with code %d (log: %s/.run.log)\n", WEXITSTATUS(status), cache_dir);
        return WEXITSTATUS(status);
    }
    return 0;
}
