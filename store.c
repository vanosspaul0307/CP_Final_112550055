#include "store.h"
#include<stdio.h>
#include <string.h>
#include <stdlib.h>

void store_init(Store *store)
{
    *store = (Store){.next_batch_id = 1};
}

void store_destroy(Store *store)
{
    Product *product = store->products;
    while (product != NULL) {
        Product *next_product = product->next;
        Batch *batch = product->batch_head;
        while (batch != NULL) {
            Batch *next_batch = batch->next;
            free(batch);
            batch = next_batch;
        }
        free(product);
        product = next_product;
    }
    store_init(store);
}

void store_set_price(Store *store, const char *product_id, int price)
{
    Product* target_product = store_find_product(store->products, product_id);
    if(target_product == NULL){
        puts("ERR NO_PRODUCT");
        return;
    }
    target_product->price = price;
    printf("OK PRICE %s %d\n", product_id, price);
}

void store_set_promotion(Store *store, const char *trigger_id,
                         int minimum_quantity, const char *discounted_id,
                         int percent)
{
    strcpy(store->promotion.discounted_id, discounted_id);
    strcpy(store->promotion.trigger_id, trigger_id);
    store->promotion.minimum_quantity = minimum_quantity;
    store->promotion.percent = percent;
    store->promotion.active = true;
    printf("OK PROMO\n");
}

static bool promotion_applies(const Promotion *promotion,
                              const Cart *cart)
{
    if (!promotion->active) {
        return false;
    }
    for (size_t i = 0; i < cart->item_count; ++i) {
        if (strcmp(promotion->trigger_id, cart->items[i].product_id) == 0) {
            return cart->items[i].quantity >= promotion->minimum_quantity;
        }
    }
    return false;
}

static int line_subtotal(int price, int quantity, int percent)
{
    return (price * quantity * percent + 50) / 100;
}

static Cart *find_cart(Store *store, const char *cart_id)
{
    for (size_t i = 0; i < STORE_MAX_CARTS; ++i) {
        if (strcmp(store->carts[i].id, cart_id) == 0) {
            return &store->carts[i];
        }
    }
    return NULL;
}

static void close_cart(Cart *cart){
    cart->id[0] = '\0';
    cart->item_count = 0;
}

void store_open_cart(Store *store, const char *cart_id)
{
    for (size_t i = 0; i < STORE_MAX_CARTS; ++i) {
        Cart *cart = &store->carts[i];
        if (cart->id[0] == '\0') {
            strcpy(cart->id, cart_id);
            cart->item_count = 0;
            printf("OK CART %s\n", cart_id);
            return;
        }
    }
}

void store_add_to_cart(Store *store, const char *cart_id,
                       const char *product_id, int quantity)
{
    Cart *cart = find_cart(store, cart_id);
    if (cart == NULL) {
        puts("ERR NO_CART");
        return;
    }
    if (store_find_product(store->products, product_id) == NULL) {
        puts("ERR NO_PRODUCT");
        return;
    }

    size_t position = 0;
    while (position < cart->item_count &&
           strcmp(cart->items[position].product_id, product_id) < 0) {
        ++position;
    }

    if (position < cart->item_count &&
        strcmp(cart->items[position].product_id, product_id) == 0) {
        cart->items[position].quantity += quantity;
    } else {
        for (size_t i = cart->item_count; i > position; --i) {
            cart->items[i] = cart->items[i - 1];
        }
        strcpy(cart->items[position].product_id, product_id);
        cart->items[position].quantity = quantity;
        ++cart->item_count;
    }

    printf("OK ADD %s %s %d\n", cart_id, product_id,
           cart->items[position].quantity);
}

static int take_fifo(Product *product, int quantity)
{
    int cost = 0;
    while (quantity > 0) {
        Batch *batch = product->batch_head;
        int taken = quantity < batch->quantity ? quantity : batch->quantity;

        cost += taken * batch->unit_cost;
        batch->quantity -= taken;
        product->stock -= taken;
        quantity -= taken;

        if (batch->quantity == 0) {
            product->batch_head = batch->next;
            if (product->batch_head == NULL) {
                product->batch_tail = NULL;
            }
            free(batch);
        }
    }
    return cost;
}

static Product *choose_gift(Product *head)
{
    Product *selected = NULL;
    int smallest_margin = 0;

    for (Product *product = head; product != NULL; product = product->next) {
        if (product->price == STORE_NO_PRICE || product->stock <= 0) {
            continue;
        }

        int margin = product->price - product->batch_head->unit_cost;

        if (selected == NULL || margin < smallest_margin) {
            selected = product;
            smallest_margin = margin;
        }
    }
    return selected;
}

void store_checkout(Store *store, const char *cart_id)
{
    Cart *cart = find_cart(store, cart_id);
    if (cart == NULL) {
        puts("ERR NO_CART");
        return;
    }

    for (size_t i = 0; i < cart->item_count; ++i) {
        const CartItem *item = &cart->items[i];
        const Product *product = store_find_product(store->products,
                                                    item->product_id);
        if (product->price == STORE_NO_PRICE) {
            puts("ERR NO_PRICE");
            close_cart(cart);
            return;
        }
        if (product->stock < item->quantity) {
            printf("ERR INSUFFICIENT %s\n", product->id);
            close_cart(cart);
            return;
        }
    }

    const Promotion *promotion = &store->promotion;
    const bool applies = promotion_applies(promotion, cart);
    int total = 0;
    int cost = 0;
    printf("RECEIPT %s\n", cart->id);
    for (size_t i = 0; i < cart->item_count; ++i) {
        const CartItem *item = &cart->items[i];
        Product *product = store_find_product(store->products, item->product_id);
        int percent = 100;
        if (applies && strcmp(product->id, promotion->discounted_id) == 0) {
            percent = promotion->percent;
        }
        int subtotal = line_subtotal(product->price, item->quantity, percent);

        total += subtotal;
        cost += take_fifo(product, item->quantity);
        printf("  %s x%d @%d", product->id, item->quantity, product->price);
        if (percent != 100) {
            printf(" *%d%%", percent);
        }
        printf(" = %d\n", subtotal);
    }

    printf("TOTAL %d\n", total);
    printf("COST %d\n", cost);

    int gifts_due = total / 1000;
    int gifts_given = 0;
    int gift_cost = 0;
    while (gifts_given < gifts_due) {

        Product *gift = choose_gift(store->products);
        if (gift == NULL) {
            break;
        }

        int unit_cost = take_fifo(gift, 1);
        gift_cost += unit_cost;
        ++gifts_given;
        printf("GIFT %s @%d\n", gift->id, unit_cost);
    }

    if (gifts_given == 0) {
        puts("GIFT none");
    }
    if (gifts_given < gifts_due) {
        printf("GIFT_SHORT %d\n", gifts_due - gifts_given);
    }

    store->totals.revenue += total;
    store->totals.cogs += cost;
    store->totals.gift_cost += gift_cost;
    printf("PROFIT %d\n", total - cost - gift_cost);
    close_cart(cart);
}

void store_query(const Store *store, const char *product_id)
{
    const Product *product = store_find_product(store->products, product_id);
    if (product == NULL) {
        puts("ERR NO_PRODUCT");
        return;
    }

    printf("QUERY %s %s price=", product->id, product->name);
    if (product->price == STORE_NO_PRICE) {
        printf("none");
    } else {
        printf("%d", product->price);
    }
    printf(" stock=%d\n", product->stock);

    for (const Batch *batch = product->batch_head; batch != NULL;
         batch = batch->next) {
        printf("  #%d qty=%d cost=%d\n", batch->id, batch->quantity, batch->unit_cost);
    }
}

void store_report(const Store *store)
{
    puts("REPORT");
    for (const Product *product = store->products; product != NULL;
         product = product->next) {
        if (product->stock == 0) {
            continue;
        }

        int value = 0;
        for (const Batch *batch = product->batch_head; batch != NULL;
             batch = batch->next) {
            value += batch->quantity * batch->unit_cost;
        }
        printf("  %s stock=%d value=%d\n", product->id, product->stock, value);
    }

    const Totals *totals = &store->totals;
    printf("REVENUE %d\n", totals->revenue);
    printf("COGS %d\n", totals->cogs);
    printf("GIFTCOST %d\n", totals->gift_cost);
    printf("PROFIT %d\n", totals->revenue - totals->cogs - totals->gift_cost);
}

Product *store_find_product(Product *head, const char *product_id){
    Product* product = head;
    while(product != NULL && strcmp(product->id, product_id) != 0){
        product = product->next;
    }
    return product;
}

Product *store_get_or_create_product(Store *store, const char *product_id, const char *name){
    Product *previous = NULL;
    Product *current = store->products;

    while (current != NULL && strcmp(current->id, product_id) < 0) {
        previous = current;
        current = current->next;
    }

    if (current != NULL && strcmp(current->id, product_id) == 0) {
        return current;
    }

    Product *new_product = malloc(sizeof *new_product);
    if (new_product == NULL) {
        return NULL;
    }

    strcpy(new_product->id, product_id);
    strcpy(new_product->name, name);
    new_product->price = STORE_NO_PRICE;
    new_product->stock = 0;
    new_product->batch_head = NULL;
    new_product->batch_tail = NULL;
    new_product->next = current;

    if (previous == NULL) {
        store->products = new_product;
    } else {
        previous->next = new_product;
    }

    return new_product;
}

bool store_append_batch(Product *product, int batch_id,int quantity, int unit_cost){
    Batch* new_batch = (Batch*)malloc(sizeof *new_batch);
    if(new_batch == NULL){
        return false;
    }

    new_batch->id = batch_id;
    new_batch->unit_cost = unit_cost;
    new_batch->next = NULL;
    new_batch->quantity = quantity;

    if (product->batch_tail == NULL) {
        product->batch_head = new_batch;
    } else {
        product->batch_tail->next = new_batch;
    }
    product->batch_tail = new_batch;

    product->stock += quantity;

    return true;
}
