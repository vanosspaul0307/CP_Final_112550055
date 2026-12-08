#include "store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void dispatch_command(Store *store, const char *command,
                             char *const arguments[])
{
    if (strcmp(command, "IMPORT") == 0) {
        store_import(store, arguments[0]);
    } else if (strcmp(command, "PRICE") == 0) {
        store_set_price(store, arguments[0], atoi(arguments[1]));
    } else if (strcmp(command, "PROMO") == 0) {
        store_set_promotion(store, arguments[0], atoi(arguments[1]),
                            arguments[2], atoi(arguments[3]));
    } else if (strcmp(command, "CART") == 0) {
        store_open_cart(store, arguments[0]);
    } else if (strcmp(command, "ADD") == 0) {
        store_add_to_cart(store, arguments[0], arguments[1], atoi(arguments[2]));
    } else if (strcmp(command, "CHECKOUT") == 0) {
        store_checkout(store, arguments[0]);
    } else if (strcmp(command, "QUERY") == 0) {
        store_query(store, arguments[0]);
    } else if (strcmp(command, "REPORT") == 0) {
        store_report(store);
    } else if (strcmp(command, "SAVE") == 0) {
        store_save(store, arguments[0]);
    } else if (strcmp(command, "LOAD") == 0) {
        store_load(store, arguments[0]);
    }
}

int main(void)
{
    const char separators[] = " \t\r\n";
    char line[STORE_LINE_MAX + 3];
    Store store;
    bool quit = false;

    store_init(&store);
    while (fgets(line, sizeof line, stdin) != NULL) {
        char *command = strtok(line, separators);
        if (command == NULL) {
            continue;
        }
        if (strcmp(command, "QUIT") == 0) {
            quit = true;
            break;
        }

        char *arguments[4] = {NULL};
        for (size_t i = 0; i < sizeof arguments / sizeof arguments[0]; ++i) {
            arguments[i] = strtok(NULL, separators);
            if (arguments[i] == NULL) {
                break;
            }
        }
        dispatch_command(&store, command, arguments);
    }

    store_destroy(&store);
    if (quit) {
        puts("BYE");
    }
    return 0;
}
