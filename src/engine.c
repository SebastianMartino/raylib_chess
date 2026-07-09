/**
 * @file engine.c
 * @brief Stockfish UCI subprocess integration.
 */
#include "engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

static FILE *s_engine_in = NULL;
static FILE *s_engine_out = NULL;
static pid_t s_engine_pid = -1;
static bool s_ready = false;

static const char *ENGINE_CANDIDATES[] = {
    "stockfish",
    "/usr/bin/stockfish",
    "/usr/local/bin/stockfish",
    NULL
};

static bool read_line_timeout(FILE *fp, char *buf, size_t size, int timeout_ms) {
    int fd = fileno(fp);
    if (fd < 0) {
        return false;
    }

    size_t pos = 0;
    while (pos + 1 < size) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        struct timeval tv = {
            .tv_sec = timeout_ms / 1000,
            .tv_usec = (timeout_ms % 1000) * 1000
        };
        int rv = select(fd + 1, &set, NULL, NULL, &tv);
        if (rv <= 0) {
            return false;
        }
        int ch = fgetc(fp);
        if (ch == EOF) {
            return false;
        }
        buf[pos++] = (char)ch;
        if (ch == '\n') {
            buf[pos] = '\0';
            return true;
        }
    }
    return false;
}

static bool engine_send(const char *cmd) {
    if (!s_engine_in) {
        return false;
    }
    if (fprintf(s_engine_in, "%s\n", cmd) < 0) {
        return false;
    }
    if (fflush(s_engine_in) != 0) {
        return false;
    }
    return true;
}

static void engine_cleanup_pipes(void) {
    if (s_engine_in) {
        fclose(s_engine_in);
        s_engine_in = NULL;
    }
    if (s_engine_out) {
        fclose(s_engine_out);
        s_engine_out = NULL;
    }
}

static void engine_reap_child(void) {
    if (s_engine_pid <= 0) {
        return;
    }
    int status = 0;
    waitpid(s_engine_pid, &status, WNOHANG);
    if (kill(s_engine_pid, 0) == 0) {
        kill(s_engine_pid, SIGTERM);
        waitpid(s_engine_pid, &status, 0);
    }
    s_engine_pid = -1;
}

/** @brief True if @p path exists and is executable (skips fork when missing). */
static bool engine_path_usable(const char *path) {
    if (strchr(path, '/') != NULL) {
        return access(path, X_OK) == 0;
    }
    return true;
}

static bool engine_child_alive(pid_t pid) {
    for (int i = 0; i < 30; i++) {
        int status = 0;
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) {
            return false;
        }
        if (w < 0) {
            return false;
        }
        usleep(10000);
    }
    return kill(pid, 0) == 0;
}

static bool engine_wait_for(const char *token, int timeout_ms) {
    char line[512];
    while (read_line_timeout(s_engine_out, line, sizeof(line), timeout_ms)) {
        if (strstr(line, token) != NULL) {
            return true;
        }
    }
    return false;
}

static bool engine_start_process(const char *path) {
    int in_pipe[2];
    int out_pipe[2];
    if (pipe(in_pipe) != 0 || pipe(out_pipe) != 0) {
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(in_pipe[0]);
        close(in_pipe[1]);
        close(out_pipe[0]);
        close(out_pipe[1]);
        return false;
    }

    if (pid == 0) {
        dup2(in_pipe[0], STDIN_FILENO);
        dup2(out_pipe[1], STDOUT_FILENO);
        close(in_pipe[0]);
        close(in_pipe[1]);
        close(out_pipe[0]);
        close(out_pipe[1]);
        execlp(path, path, (char *)NULL);
        _exit(127);
    }

    close(in_pipe[0]);
    close(out_pipe[1]);

    if (!engine_child_alive(pid)) {
        close(in_pipe[1]);
        close(out_pipe[0]);
        return false;
    }

    s_engine_pid = pid;
    s_engine_in = fdopen(in_pipe[1], "w");
    s_engine_out = fdopen(out_pipe[0], "r");
    if (!s_engine_in || !s_engine_out) {
        engine_cleanup_pipes();
        engine_reap_child();
        return false;
    }
    setvbuf(s_engine_in, NULL, _IONBF, 0);
    return true;
}

bool engine_init(void) {
    if (s_ready) {
        return true;
    }

    static bool sigpipe_ignored = false;
    if (!sigpipe_ignored) {
        signal(SIGPIPE, SIG_IGN);
        sigpipe_ignored = true;
    }

    for (int i = 0; ENGINE_CANDIDATES[i]; i++) {
        const char *path = ENGINE_CANDIDATES[i];
        if (!engine_path_usable(path)) {
            continue;
        }
        if (!engine_start_process(path)) {
            continue;
        }
        if (!engine_send("uci") || !engine_wait_for("uciok", 3000)) {
            engine_shutdown();
            continue;
        }
        if (!engine_send("isready") || !engine_wait_for("readyok", 3000)) {
            engine_shutdown();
            continue;
        }
        if (!engine_send("ucinewgame")) {
            engine_shutdown();
            continue;
        }
        s_ready = true;
        return true;
    }
    return false;
}

void engine_shutdown(void) {
    if (s_engine_in) {
        engine_send("quit");
    }
    engine_cleanup_pipes();
    engine_reap_child();
    s_ready = false;
}

bool engine_available(void) {
    return s_ready;
}

const char *engine_name(void) {
    return s_ready ? "Stockfish" : "Built-in";
}

bool engine_best_move(const Board *board, int depth, Move *out) {
    if (!s_ready || !board || !out || depth < 1) {
        return false;
    }

    char fen[128];
    if (!board_to_fen(board, fen, sizeof(fen))) {
        return false;
    }

    char cmd[192];
    snprintf(cmd, sizeof(cmd), "position fen %s", fen);
    if (!engine_send(cmd)) {
        return false;
    }

    snprintf(cmd, sizeof(cmd), "go depth %d", depth);
    if (!engine_send(cmd)) {
        return false;
    }

    char line[256];
    int timeout_total = 8000 + depth * 400;
    while (read_line_timeout(s_engine_out, line, sizeof(line), timeout_total)) {
        if (strncmp(line, "bestmove ", 9) != 0) {
            continue;
        }
        char uci[16];
        if (sscanf(line + 9, "%15s", uci) != 1) {
            return false;
        }
        if (strcmp(uci, "(none)") == 0) {
            return false;
        }
        return board_move_from_uci(board, uci, out);
    }
    return false;
}
