#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "storage.h"
#include "commands.h"

#define VERSION "0.2.0"

static void print_usage(void) {
    printf("ohbobispft -- planner v%s\n", VERSION);
    printf("Usage:\n");
    printf("  ohbobispft              Show plan grid (default)\n");
    printf("  ohbobispft np           New plan (default: tomorrow)\n");
    printf("  ohbobispft np -w        New weekly plan\n");
    printf("  ohbobispft np -m        New monthly plan\n");
    printf("  ohbobispft np -y        New yearly plan\n");
    printf("  ohbobispft np -d DATE   New plan for DATE\n");
    printf("  ohbobispft sp           Show plan grid\n");
    printf("  ohbobispft sp -d DATE   Show grid starting at DATE\n");
    printf("  ohbobispft ep           Edit existing plan\n");
    printf("  ohbobispft ep -w        Edit weekly plan\n");
    printf("  ohbobispft ep -m        Edit monthly plan\n");
    printf("  ohbobispft ep -y        Edit yearly plan\n");
    printf("  ohbobispft ep -d DATE   Edit plan for DATE\n");
    printf("  ohbobispft -h, --help   Show this help\n");
    printf("  ohbobispft -v, --version Show version\n");
    printf("\nData directory: %s\n", storage_dir());
}

int main(int argc, char *argv[]) {
    if (!storage_init()) {
        fprintf(stderr, "error: could not initialize data storage\n");
        return 1;
    }

    if (argc < 2) {
        return cmd_sp(argc, argv);
    }

    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage();
        return 0;
    }

    if (strcmp(argv[1], "-v") == 0 || strcmp(argv[1], "--version") == 0) {
        printf("ohbobispft (planner) v%s\n", VERSION);
        return 0;
    }

    if (strcmp(argv[1], "np") == 0) {
        return cmd_np(argc, argv);
    }

    if (strcmp(argv[1], "sp") == 0) {
        return cmd_sp(argc, argv);
    }

    if (strcmp(argv[1], "ep") == 0) {
        return cmd_ep(argc, argv);
    }

    print_usage();
    return 1;
}
