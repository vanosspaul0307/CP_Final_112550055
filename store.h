#ifndef STORE_H
#define STORE_H

#include <stdbool.h>
#include <stddef.h>

enum {
    STORE_ID_MAX = 15,
    STORE_NAME_MAX = 31,
    STORE_LINE_MAX = 128,
    STORE_MAX_PRODUCTS = 100,
    STORE_MAX_CARTS = 10,
    STORE_NO_PRICE = -1
};

typedef struct Batch {
    int id;
    int quantity;
    int unit_cost;
    struct Batch *next;
} Batch;

typedef struct Product {
    char id[STORE_ID_MAX + 1];
    char name[STORE_NAME_MAX + 1];
    int price;
    int stock;
    Batch *batch_head;
    Batch *batch_tail;
    struct Product *next;
} Product;

typedef struct {
    char product_id[STORE_ID_MAX + 1];
    int quantity;
} CartItem;

typedef struct {
    char id[STORE_ID_MAX + 1];
    size_t item_count;
    CartItem items[STORE_MAX_PRODUCTS];
} Cart;

typedef struct {
    bool active;
    char trigger_id[STORE_ID_MAX + 1];
    int minimum_quantity;
    char discounted_id[STORE_ID_MAX + 1];
    int percent;
} Promotion;

typedef struct {
    int revenue;
    int cogs;
    int gift_cost;
} Totals;

typedef struct {
    Product *products;
    int next_batch_id;
    Promotion promotion;
    Totals totals;
    Cart carts[STORE_MAX_CARTS];
} Store;

void store_init(Store *store);
void store_destroy(Store *store);

void store_set_price(Store *store, const char *product_id, int price);
void store_set_promotion(Store *store, const char *trigger_id,
                         int minimum_quantity, const char *discounted_id,
                         int percent);
void store_open_cart(Store *store, const char *cart_id);
void store_add_to_cart(Store *store, const char *cart_id,
                       const char *product_id, int quantity);
void store_checkout(Store *store, const char *cart_id);
void store_query(const Store *store, const char *product_id);
void store_report(const Store *store);

void store_import(Store *store, const char *path);
void store_save(const Store *store, const char *path);
void store_load(Store *store, const char *path);

Product *store_find_product(Product *head, const char *product_id);
Product *store_get_or_create_product(Store *store, const char *product_id,
                                     const char *name);
bool store_append_batch(Product *product, int batch_id,
                         int quantity, int unit_cost);

#endif
