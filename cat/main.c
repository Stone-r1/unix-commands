#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>

#define MAX_COMMANDS 128
#define MAX_FILES 128
#define BUFFER_SIZE 4096 // 4KB
#define OUTPUT_BUFFER_SIZE 8192

#define FILE_SEPARATOR 0x1F


typedef struct
cat_commands {
    // simple version - only two commands (-b, -n)
    long enumerate_all_lines;
    long enumerate_filled_lines;
    char **file_names;
} cat_t;

int
command_handler(char *commands[], const int n, cat_t *cat) {
    for (int i = 0; i < n; i++) {
        if (strncmp(commands[i], "-b", 2) == 0) {
            cat->enumerate_filled_lines = 1;
        } else if (strncmp(commands[i], "-n", 2) == 0) {
            cat->enumerate_all_lines = 1;
        } else {
            return 1;
        }
    }

    return 0;
}

int
validate_file_exists(const char *file) {
    const FILE *f = fopen(file, "r");

    if (f == NULL) {
        return 1;
    }

    return 0;
}

void // interactive mode (simplified)
handle_interactive(int lastFile, cat_t *cat) {
    if (!lastFile) {
        ssize_t line_len;
        char *new_line = NULL;
        size_t line_cap = 0;

        while ((line_len = getline(&new_line, &line_cap, stdin)) > 0) {
            if (cat->enumerate_all_lines) {
                printf("%6ld\t%s", cat->enumerate_all_lines++, new_line);
            } else if (cat->enumerate_filled_lines) {
                if (new_line[0] == '\n' || new_line[0] == '\0') {
                    printf("%s", new_line);
                } else {
                    printf("%6ld\t%s", cat->enumerate_filled_lines++, new_line);
                }
            } else {
                printf("%s", new_line);
            }
        }

        free(cat->file_names);
        exit(EXIT_SUCCESS);
    }
}

static int
write_all(int fd, const char* line, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, line, len);

        if (n == -1) {
            return -1;
        }

        len -= n;
        line += n;
    }

    return 0;
}

static int
append_to_output(char *output_buffer, size_t *output_used, const char *data, size_t len) {
    while (len > 0) {
        size_t available = OUTPUT_BUFFER_SIZE - (*output_used);
        size_t to_copy = len > available ? available : len;

        memcpy(output_buffer + *output_used, data, to_copy);

        *output_used += to_copy;
        len -= to_copy;
        data += to_copy;

        if (*output_used == OUTPUT_BUFFER_SIZE) {
            if (write_all(STDOUT_FILENO, output_buffer, *output_used) == -1) {
                perror("write");
                return -1;
            }

            *output_used = 0;
        }
    }

    return 0;
}

static int
flush_output(char *output_buffer, size_t *output_used) {
    if (*output_used == 0) {
        return 0;
    }

    const int result = write_all(STDOUT_FILENO, output_buffer, *output_used);
    *output_used = 0;

    return result;
}

// argv can be one of those: [file name, command name, '-'] | prolly won't do the last one
// filename space filename -> concatenate
// filename command filename -> error
// commands are stackable
int
main(const int args, char *argv[]) {

    // NOTE: test heap/stack on memory consumption later
    char *commands[MAX_COMMANDS];
    char *files[MAX_FILES];

    int lastCommand = 0;
    int lastFile = 0;

    for (int i = 1; i < args; i++) {
        if (argv[i][0] != '-') {
            files[lastFile++] = argv[i];
            continue;
        }

        commands[lastCommand++] = argv[i];
    }

    cat_t cat;
    cat.enumerate_all_lines = 0;
    cat.enumerate_filled_lines = 0;
    cat.file_names = NULL;

    // validate files exist if present
    if (lastFile) {
        int i = 0;

        while (i < lastFile && !validate_file_exists(files[i])) {
            i++;
        }

        if (i < lastFile) {
            perror("File doesn't exist");
            return EXIT_FAILURE;
        }

        cat.file_names = malloc(sizeof(char *) * lastFile);

        for (i = 0; i < lastFile; i++) {
            cat.file_names[i] = files[i];
        }
    }

    if (lastCommand && command_handler(commands, lastCommand, &cat)) {
        perror("Unknown command");
        free(cat.file_names);
        return EXIT_FAILURE;
    }

    char buffer[BUFFER_SIZE + 5];
    char output_buffer[OUTPUT_BUFFER_SIZE + 5];

    handle_interactive(lastFile, &cat);

    int pipe_fd[2];

    if (pipe(pipe_fd) == -1) {
        perror("pipe() failed");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    // child reads from the pipe
    if (pid == 0) {
        int file = 0;
        ssize_t bytes_read;

        close(pipe_fd[STDIN_FILENO]);

        while (file < lastFile) {
            int fd = open(cat.file_names[file], O_RDONLY);

            if (fd == -1) {
                perror(cat.file_names[file]);
                return EXIT_FAILURE;
            }

            while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
                ssize_t bytes_written = 0;

                while (bytes_written < bytes_read) {
                    ssize_t n = write(pipe_fd[STDOUT_FILENO], buffer + bytes_written, bytes_read - bytes_written);

                    if (n == -1) {
                        perror("write() failed");
                        close(fd);
                        close(pipe_fd[STDOUT_FILENO]);
                        return EXIT_FAILURE;
                    }

                    bytes_written += n;
                }
            }

            if (bytes_read == -1) {
                perror("read");
                return EXIT_FAILURE;
            }

            file++;
            close(fd);

            // append marker 0x1F (Unit Separator)
            if (cat.enumerate_all_lines || cat.enumerate_filled_lines) {
                const char marker = FILE_SEPARATOR;

                if (write_all(pipe_fd[STDOUT_FILENO], &marker, 1) == -1) {
                    perror("write() failed");
                    return EXIT_FAILURE;
                }
            }
        }

        close(pipe_fd[STDOUT_FILENO]);
    } else { // parent process
        close(pipe_fd[STDOUT_FILENO]);

        ssize_t bytes_read;
        size_t output_used = 0;
        int at_line_start = 1;

        while ((bytes_read = read(pipe_fd[STDIN_FILENO], buffer, BUFFER_SIZE)) > 0) {
            if (!(cat.enumerate_all_lines) && !(cat.enumerate_filled_lines)) {
                if (write_all(STDOUT_FILENO, buffer, bytes_read) == -1) {
                    perror("write() failed");
                    return EXIT_FAILURE;
                }

                continue;
            }

            char *chunk_ptr = buffer;
            char *chunk_end = buffer + bytes_read;

            while (chunk_ptr < chunk_end) {
                char *sep = memchr(chunk_ptr, FILE_SEPARATOR, chunk_end - chunk_ptr);
                char *ptr = chunk_ptr;
                char *end = sep ? sep : chunk_end;

                // prioritizes all lines even when both (-n -b) are present
                if (cat.enumerate_all_lines) {
                    // copy everything including '\n' -> insert enumeration thing -> insert the rest including '\n'
                    while (ptr < end) {
                        if (at_line_start) {
                            char line_number[32];
                            int len = snprintf(line_number, sizeof(line_number), "%6ld\t", cat.enumerate_all_lines++);
                            append_to_output(output_buffer, &output_used, line_number, len);
                        }

                        char *new_line = memchr(ptr, '\n', end - ptr);
                        char *stop = new_line ? new_line + 1 : end;

                        append_to_output(output_buffer, &output_used, ptr, stop - ptr);

                        at_line_start = (new_line != NULL);
                        ptr = stop;
                    }
                } else if (cat.enumerate_filled_lines) {
                    // if I see newline right after another newline I skip it
                    // while (prev new line pos == new line pos - 1) continue
                    while (ptr < end) {
                        if (at_line_start && *ptr != '\n') {
                            char line_number[32];
                            int len = snprintf(line_number, sizeof(line_number), "%6ld\t", cat.enumerate_filled_lines++);
                            append_to_output(output_buffer, &output_used, line_number, len);
                        }

                        char *new_line = memchr(ptr, '\n', end - ptr);
                        char *stop = new_line ? new_line + 1 : end;

                        append_to_output(output_buffer, &output_used, ptr, stop - ptr);

                        at_line_start = (new_line != NULL);
                        ptr = stop;
                    }
                }

                if (sep) {
                    cat.enumerate_all_lines = cat.enumerate_all_lines ? 1 : 0;
                    cat.enumerate_filled_lines = cat.enumerate_filled_lines ? 1 : 0;
                    chunk_ptr = sep + 1;

                    // If separator was found its different file so start count from 1
                    at_line_start = 1;
                } else {
                    chunk_ptr = chunk_end;
                }
            }
        }

        if (flush_output(output_buffer, &output_used) == -1) {
            perror("write");
            return EXIT_FAILURE;
        }

        if (bytes_read == -1) {
            perror("read");
            return EXIT_FAILURE;
        }

        close(pipe_fd[STDIN_FILENO]);

        // do not terminate before the child
        if (wait(NULL) == -1) {
            perror("wait");
            return EXIT_FAILURE;
        }
    }

    free(cat.file_names);
    return EXIT_SUCCESS;
}

// cat something