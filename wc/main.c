#include <wchar.h>
#include <locale.h>
#include <unistd.h>
#include <stdlib.h>
#include <_string.h>


#define ALLOWED_ARGUMENTS "lwcL"

#define INTERACTIVE_MODE 0
#define NORMAL_MODE 1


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
parse_arguments(const int args, char *argv[], wc_t *wc) {

    if (args <= 0) {
        exit(EXIT_FAILURE);
    }

    int opt;
    while ((opt = getopt(args, argv, ALLOWED_ARGUMENTS)) != -1) {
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

int
main(const int args, char *argv[]) {
    setlocale(LC_ALL, "");

    wc_t wc;
    initialize_wc(&wc);
    const ssize_t status = parse_arguments(args, argv, &wc);

    if (status == INTERACTIVE_MODE) {
        printf("Interactive mode detected\n");
    } else if (status == NORMAL_MODE) {
        printf("Normal mode detected\n");
    } else {
        fprintf(stderr, "Unknown error\n");
        return -1;
    }

    return 0;
}
