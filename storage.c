#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void store_import(Store *store, const char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }

    char line[STORE_LINE_MAX + 3];
    int batch_count = 0;
    bool allocation_failed = false;
    while (fgets(line, sizeof line, file) != NULL) {
        char *id_end = strstr(line, "###");
        char *name = id_end + 3;
        char *name_end = strstr(name, "@@@");
        char *quantity_text = name_end + 3;
        char *quantity_end = strstr(quantity_text, "&&&");

        *id_end = '\0';
        *name_end = '\0';
        *quantity_end = '\0';

        int quantity = atoi(quantity_text);
        int unit_cost = atoi(quantity_end + 3);
        Product *product = store_get_or_create_product(store, line, name);
        if (product == NULL ||
            !store_append_batch(product, store->next_batch_id, quantity, unit_cost)) {
            allocation_failed = true;
            break;
        }

        ++store->next_batch_id;
        ++batch_count;
    }

    int read_failed = ferror(file);
    fclose(file);
    if (allocation_failed || read_failed) {
        store_destroy(store);
        exit(EXIT_FAILURE);
    }
    printf("OK IMPORT %d\n", batch_count);
}

void store_save(const Store *store, const char *path)
{
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }

    int product_count = 0;
    int batch_count = 0;
    for (const Product *product = store->products; product != NULL;
         product = product->next) {
        ++product_count;
        for (const Batch *batch = product->batch_head; batch != NULL;
             batch = batch->next) {
            if (batch->quantity > 0) {
                ++batch_count;
            }
        }
    }

    fprintf(file, "NEXT_BATCH %d\n", store->next_batch_id);
    fprintf(file, "PRODUCTS %d\n", product_count);
    for (const Product *product = store->products; product != NULL;
         product = product->next) {
        fprintf(file, "%s %d\n%s\n", product->id, product->price, product->name);
    }

    const Promotion *promotion = &store->promotion;
    fprintf(file, "PROMO %d\n", promotion->active ? 1 : 0);
    if (promotion->active) {
        fprintf(file, "%s %d %s %d\n", promotion->trigger_id,
                promotion->minimum_quantity, promotion->discounted_id,
                promotion->percent);
    }
    fprintf(file, "TOTALS %d %d %d\n", store->totals.revenue,
            store->totals.cogs, store->totals.gift_cost);
    fprintf(file, "BATCHES %d\n", batch_count);
    for (const Product *product = store->products; product != NULL;
         product = product->next) {
        for (const Batch *batch = product->batch_head; batch != NULL;
             batch = batch->next) {
            if (batch->quantity > 0) {
                fprintf(file, "%s %d %d %d\n", product->id, batch->id,
                        batch->quantity, batch->unit_cost);
            }
        }
    }

    int write_failed = ferror(file);
    int close_failed = fclose(file);
    if (write_failed || close_failed != 0) {
        exit(EXIT_FAILURE);
    }
    puts("OK SAVE");
}

static bool read_line(FILE *file, char *line, size_t capacity)
{
    if (fgets(line, capacity, file) == NULL) {
        return false;
    }
    line[strcspn(line, "\r\n")] = '\0';
    return true;
}

void store_load(Store *store, const char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        puts("ERR FILE_OPEN");
        return;
    }

    Store loaded;
    store_init(&loaded);
    char line[STORE_LINE_MAX + 3];
    int product_count;
    int promo_count;
    int batch_count;

    if (!read_line(file, line, sizeof line) ||
        sscanf(line, "NEXT_BATCH %d", &loaded.next_batch_id) != 1 ||
        !read_line(file, line, sizeof line) ||
        sscanf(line, "PRODUCTS %d", &product_count) != 1) {
        goto load_failed;
    }
    for (int i = 0; i < product_count; ++i) {
        char product_id[STORE_ID_MAX + 1];
        int price;
        if (!read_line(file, line, sizeof line) ||
            sscanf(line, "%15s %d", product_id, &price) != 2 ||
            !read_line(file, line, sizeof line)) {
            goto load_failed;
        }
        Product *product = store_get_or_create_product(&loaded, product_id, line);
        if (product == NULL) {
            goto load_failed;
        }
        product->price = price;
    }

    if (!read_line(file, line, sizeof line) ||
        sscanf(line, "PROMO %d", &promo_count) != 1) {
        goto load_failed;
    }
    if (promo_count == 1) {
        Promotion *promotion = &loaded.promotion;
        if (!read_line(file, line, sizeof line) ||
            sscanf(line, "%15s %d %15s %d", promotion->trigger_id,
                   &promotion->minimum_quantity, promotion->discounted_id,
                   &promotion->percent) != 4) {
            goto load_failed;
        }
        promotion->active = true;
    }
    if (!read_line(file, line, sizeof line) ||
        sscanf(line, "TOTALS %d %d %d", &loaded.totals.revenue,
               &loaded.totals.cogs, &loaded.totals.gift_cost) != 3 ||
        !read_line(file, line, sizeof line) ||
        sscanf(line, "BATCHES %d", &batch_count) != 1) {
        goto load_failed;
    }
    for (int i = 0; i < batch_count; ++i) {
        char product_id[STORE_ID_MAX + 1];
        int batch_id;
        int quantity;
        int unit_cost;
        if (!read_line(file, line, sizeof line) ||
            sscanf(line, "%15s %d %d %d", product_id, &batch_id,
                   &quantity, &unit_cost) != 4) {
            goto load_failed;
        }
        Product *product = store_find_product(loaded.products, product_id);
        if (product == NULL ||
            !store_append_batch(product, batch_id, quantity, unit_cost)) {
            goto load_failed;
        }
    }

    int close_failed = fclose(file);
    file = NULL;
    if (close_failed != 0) {
        goto load_failed;
    }
    store_destroy(store);
    *store = loaded;
    puts("OK LOAD");
    return;

load_failed:
    if (file != NULL) {
        fclose(file);
    }
    store_destroy(&loaded);
    store_destroy(store);
    exit(EXIT_FAILURE);
}
