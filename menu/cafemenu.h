#ifndef CAFE_MENU_H
#define CAFE_MENU_H

#include <vector>
#include "menuitem.h"

/*
 * The menu's items (with prices and recipes) are loaded from the database.
 */
class CafeMenu {
private:
    std::vector<MenuItem> items;

public:
    CafeMenu() = default;
    explicit CafeMenu(const std::vector<MenuItem>& menuItems) : items(menuItems) {}

    const std::vector<MenuItem>& getItems() const {
        //returns a read-only reference to the cafe's default menu items and their recipes
        return items;
    }

    void setPriceCents(std::size_t index, int cents) {
        items.at(index).setPriceCents(cents);
    }
};

#endif
