#include <locale.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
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

    wc->files = malloc((files_end - files_start) * sizeof(char *));

    for (size_t i = 0; argv[files_start] != NULL;) {
        wc->files[i++] = argv[files_start++];
    }

    return NORMAL_MODE;
}

size_t
get_words(const char *line) {
    // '\t' | ' ' | '\n'
    size_t words = 0;
    char last_word = 0;

    for (size_t i = 0; line[i] != '\0'; i++) {
        if ((line[i] == '\t' || line[i] == ' ' || line[i] == '\n')
            && (last_word != '\t' && last_word != ' ')) {
            words++;
        }

        last_word = line[i];
    }

    return words;
}

void
handle_interactive_mode(wc_t *wc) {
    // by default if there are no options provided, set -l -w -c
    if (wc->number_of_lines == -1
        && wc->number_of_words == -1
        && wc->number_of_bytes == -1
        && wc->longest_line_length == -1) {
        wc->number_of_lines = 0;
        wc->number_of_words = 0;
        wc->number_of_bytes = 0;
    }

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

        printf("\n");
    } else {
        perror("read");
        exit(EXIT_FAILURE);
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
            printf("normal mode status - %zu\n", status);
            break;
        } default: {
            fprintf(stderr, "Unknown error\n");
            exit(EXIT_FAILURE);
        }
    }

    return 0;
}
