#include <locale.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>


#define ALLOWED_ARGUMENTS "lwcL"

#define INTERACTIVE_MODE 0
#define NORMAL_MODE 1

#define BUFFER_SIZE 4096

// TODO: Adapt for wide characters later


typedef struct {
    ssize_t number_of_lines; // -l
    ssize_t number_of_words; // -w
    ssize_t number_of_bytes; // -c
    ssize_t longest_line_length; // -L
    char **files;
} wc_t;


void
initialize_wc(wc_t *wc) {
    wc->number_of_lines = -1;
    wc->number_of_words = -1;
    wc->number_of_bytes = -1;
    wc->longest_line_length = -1;
    wc->files = NULL;
}

// get_files_position only check the first valid file after all the arguments
// it may detect something with '-' after the file (if -1 wasn't returned)
// but it will it count it as file name, rather than argument (as it should)
ssize_t
get_files_position(char *argv[]) {
    for (ssize_t i = 1; argv[i] != NULL; i++) {
        if (argv[i][0] != '-') {
            return i;
        }
    }

    return -1;
}

ssize_t
parse_arguments(const int argc, char *argv[], wc_t *wc) {

    if (argc <= 0) {
        exit(EXIT_FAILURE);
    }

    int opt;
    while ((opt = getopt(argc, argv, ALLOWED_ARGUMENTS)) != -1) {
        switch (opt) {
            case 'l': {
                wc->number_of_lines = 0;
                break;
            } case 'w': {
                wc->number_of_words = 0;
                break;
            } case 'c': {
                wc->number_of_bytes = 0;
                break;
            } case 'L': {
                wc->longest_line_length = 0;
                break;
            } default: {
                fprintf(stderr, "Unknown option -%c\n", opt);
                return -1;
            }
        }
    }

    ssize_t files_start = get_files_position(argv);

    if (files_start == -1) {
        return INTERACTIVE_MODE;
    }

    ssize_t files_end = files_start;

    // count anything after arguments as files
    while (argv[files_end] != NULL) {
        files_end++;
    }

    // malloc doesn't initialize anything so set files_end to NULL explicitly
    wc->files = malloc((files_end - files_start + 1) * sizeof(char *));
    wc->files[files_end - files_start + 1] = NULL;

    for (size_t i = 0; argv[files_start] != NULL;) {
        wc->files[i++] = argv[files_start++];
    }

    return NORMAL_MODE;
}

size_t
get_words(const char *line) {
    // '\t' | ' ' | '\n'
    size_t words = 0;
    char last_word = ' ';

    for (size_t i = 0; line[i] != '\n' && line[i] != '\0'; i++) {
        if (line[i] != '\t' && line[i] != ' ' && (last_word == '\t' || last_word == ' ')) {
            words++;
        }

        last_word = line[i];
    }

    return words;
}

void
set_wc_default_options(wc_t *wc) {
    if (wc->number_of_lines == -1
    && wc->number_of_words == -1
    && wc->number_of_bytes == -1
    && wc->longest_line_length == -1) {
        wc->number_of_lines = 0;
        wc->number_of_words = 0;
        wc->number_of_bytes = 0;
    }
}

void
output_wc_stats(const wc_t *wc, const char *filename) {
    if (wc->number_of_lines >= 0) {
        printf("%8zu", wc->number_of_lines);
    }

    if (wc->number_of_words >= 0) {
        printf("%8zu", wc->number_of_words);
    }

    if (wc->number_of_bytes >= 0) {
        printf("%8zu", wc->number_of_bytes);
    }

    if (wc->longest_line_length >= 0) {
        printf("%8zu", wc->longest_line_length);
    }

    if (filename != NULL) {
        printf(" %s\n", filename);
    }
}

void
handle_interactive_mode(wc_t *wc) {
    // by default if there are no options provided, set -l -w -c
    set_wc_default_options(wc);

    char *line = NULL;
    size_t line_capacity = 0;

    while (getline(&line, &line_capacity, stdin) != -1) {
        ssize_t line_len = (ssize_t) strlen(line);

        if (wc->number_of_lines >= 0) {
            wc->number_of_lines++;
        }

        if (wc->number_of_words >= 0) {
            wc->number_of_words += (ssize_t) get_words(line);
        }

        if (wc->number_of_bytes >= 0) {
            wc->number_of_bytes += line_len;
        }

        if (wc->longest_line_length >= 0) {
            wc->longest_line_length = wc->longest_line_length > line_len ? wc->longest_line_length : line_len;
        }
    }

    if (feof(stdin)) {
        // check active flags
        // outputs flags in the same order as present in wc_t
        output_wc_stats(wc, NULL);

        printf("\n");
    } else {
        perror("read");
        exit(EXIT_FAILURE);
    }
}

void
update_wc_values(wc_t *wc, ssize_t line_len, const char *line, const char is_last) {
    if (wc->number_of_lines >= 0 && !is_last) {
        wc->number_of_lines++;
    }

    if (wc->number_of_words >= 0) {
        wc->number_of_words += (ssize_t) get_words(line);
    }

    if (wc->number_of_bytes >= 0) {
        wc->number_of_bytes += line_len + (is_last ? 0 : 1);
    }

    if (wc->longest_line_length >= 0) {
        wc->longest_line_length = wc->longest_line_length > line_len ? wc->longest_line_length : line_len;
    }
}

void
validate_all_files_exist(const wc_t *wc) {
    for (size_t file_idx = 0; wc->files[file_idx] != NULL; file_idx++) {
        const char *file = wc->files[file_idx];

        int fd = open(file, O_RDONLY);

        if (fd == -1) {
            perror(wc->files[file_idx]);
            free(wc->files);
            exit(EXIT_FAILURE);
        }

        close(fd);
    }
}

void
handle_normal_mode(wc_t *wc) {
    set_wc_default_options(wc);
    validate_all_files_exist(wc);

    ssize_t total_number_of_lines = -1;
    ssize_t total_number_of_words = -1;
    ssize_t total_number_of_bytes = -1;
    ssize_t total_longest_line_length = -1;

    char buffer[BUFFER_SIZE];

    ssize_t file_idx;
    for (file_idx = 0; wc->files[file_idx] != NULL; file_idx++) {
        const char *file = wc->files[file_idx];

        int fd = open(file, O_RDONLY);

        if (fd == -1) {
            perror(file);
            free(wc->files);
            exit(EXIT_FAILURE);
        }

        ssize_t bytes_read;
        ssize_t line_len = 0;
        char *chunk_start = buffer;
        char *chunk_end = NULL;

        // Logic
        // chunk_start = start of the buffer
        // chunk_end = find the first new line or null terminator
        // get amount of words and bytes in that substring chunk_end - chunk_start
        // update chunk_start = chunk_end + 1
        // do that until null terminator was found
        while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
            while ((chunk_end = memchr(chunk_start, '\n', bytes_read - (size_t)(chunk_start - buffer))) != NULL) {
                line_len = chunk_end - chunk_start;

                char line[line_len + 1];
                memcpy(line, chunk_start, line_len);
                line[line_len] = '\0';

                update_wc_values(wc, line_len, line, 0);
                chunk_start = chunk_end + 1;
            }

            // line_len is old value - needs update
            // chunk_start is the start of the line
            // chunk_end is null (EOF reached)
            // update line_len

            line_len = bytes_read - (chunk_start - buffer);

            char line[line_len + 1];
            memcpy(line, chunk_start, line_len);
            line[line_len] = '\0';

            update_wc_values(wc, line_len, line, 1);
            chunk_start = buffer;
        }

        output_wc_stats(wc, file);

        if (wc->number_of_lines >= 0) {
            if (total_number_of_lines < 0) {
                total_number_of_lines = 0;
            }

            total_number_of_lines += wc->number_of_lines;
            wc->number_of_lines = 0;
        }

        if (wc->number_of_words >= 0) {
            if (total_number_of_words < 0) {
                total_number_of_words = 0;
            }

            total_number_of_words += wc->number_of_words;
            wc->number_of_words = 0;
        }

        if (wc->number_of_bytes >= 0) {
            if (total_number_of_bytes < 0) {
                total_number_of_bytes = 0;
            }

            total_number_of_bytes += wc->number_of_bytes;
            wc->number_of_bytes = 0;
        }

        if (wc->longest_line_length >= 0) {
            if (total_longest_line_length < 0) {
                total_longest_line_length = 0;
            }

            total_longest_line_length = total_longest_line_length > wc->longest_line_length ? total_longest_line_length : wc->longest_line_length;
            wc->longest_line_length = 0;
        }

        close(fd);
    }

    if (file_idx > 1) {
        wc->number_of_lines = total_number_of_lines;
        wc->number_of_words = total_number_of_words;
        wc->number_of_bytes = total_number_of_bytes;
        wc->longest_line_length = total_longest_line_length;

        output_wc_stats(wc, "total");
    }
}

int
main(const int argc, char *argv[]) {
    setlocale(LC_ALL, "");

    wc_t wc;
    initialize_wc(&wc);

    ssize_t status;
    switch (status = parse_arguments(argc, argv, &wc)) {
        case INTERACTIVE_MODE: {
            handle_interactive_mode(&wc);
            break;
        } case NORMAL_MODE: {
            handle_normal_mode(&wc);
            free(wc.files);
            break;
        } default: {
            fprintf(stderr, "Unknown error with status %zu\n", status);
            exit(EXIT_FAILURE);
        }
    }

    return 0;
}
