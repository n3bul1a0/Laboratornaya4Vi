#include <stdio.h>

struct Persona{
    char name [100];
    char surname [100];
    size_t age;
    size_t id;

};



int main()
{
    struct Persona hum1 = {"ivanov", "ivan", 18, 281729179};
    //int sizej = sizeof(hum1);
    //hum1.age = 19;
    //hum1.id = 8675558;
    printf("Fi: name = %s, surname = %s, age = %d, id = %d \n", hum1.name, hum1.surname, hum1.age, hum1.id);

}

//чтобы обратиться к полю через . нужно разыменовать указатель через *