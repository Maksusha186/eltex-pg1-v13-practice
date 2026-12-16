#ifndef ADDRESS_H
#define ADDRESS_H
#define COUNTRY_LENGTH 50
#define CITY_LENGTH 50
#define STREET_LENGTH 50
#define BUILDING_LENGTH 20
#define FLAT_LENGTH 20
#include <string.h>
typedef struct {
    char country[COUNTRY_LENGTH + 1];
    char city[CITY_LENGTH + 1];
    char street[STREET_LENGTH + 1];
    char building[BUILDING_LENGTH + 1];
    char flat[FLAT_LENGTH + 1];
} address;
void init_address(address* a);
#endif