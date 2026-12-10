#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>


//Больше всего возможностей у 4варианта addToHead(struct point **list, int x, int y))
//он напрямую обновляет исходный указатель головы списка (*list), позволяет отличить ошибку выделения памяти (NULL) от успеха (возвращает адрес нового узла)
//сразу даёт вызывающему коду указатель на добавленный элемент


struct point {
    int x;
    int y;
    struct point *next;
};

bool addBefore(struct point **list, int xx, int yy, int newX, int newY) {
    if (list == NULL || *list == NULL) {
        return false;
    }

    struct point *prev = NULL;
    struct point *current = *list;


    while (current != NULL && !(current->x == xx && current->y == yy)) {
        prev = current;
        current = current->next;
    }

    if (current == NULL) {
        return false;
    }

    struct point *newNode = (struct point *)malloc(sizeof(struct point));
    if (newNode == NULL) {
        return false;
    }

    newNode->x = newX;
    newNode->y = newY;
    newNode->next = current;

    if (prev == NULL) {

        *list = newNode;
    } else {

        prev->next = newNode;
    }

    return true;
}


