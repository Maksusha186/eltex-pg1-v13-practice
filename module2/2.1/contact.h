#ifndef CONTACT_H
#define CONTACT_H
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "names.h"
#include "address.h"
#define SOCIAL_MEDIA_LINKS_CAPACITY_INCREASE_STEP 10
#define EMAILS_CAPACITY_INCREASE_STEP 10
#define PHONE_NUMBERS_CAPACITY_INCREASE_STEP 10
#define SOCIAL_MEDIA_LINK_SIZE 1000
#define EMAIL_SIZE 255
#define PHONE_NUMBER_SIZE 20
#define WORKPLACE_SIZE 100
#define POSITION_SIZE 50
typedef struct {
    uint64_t id;
    names names;
    address address;
    char workplace[WORKPLACE_SIZE + 1];
    char position[POSITION_SIZE + 1];
    size_t social_media_links_quan;
    size_t social_media_links_capacity;
    char** social_media_links;
    size_t emails_quan;
    size_t emails_capacity;
    char** emails;
    size_t phone_numbers_quan;
    size_t phone_numbers_capacity;
    char** phone_numbers;
} contact;
int init_contact(contact* c);
int add_social_media_link_to_contact(contact* c, const char* new_link);
int delete_social_media_link_from_contact(contact* c, uint64_t ind);
int add_email_to_contact(contact* c, const char* new_email);
int delete_email_from_contact(contact* c, uint64_t ind);
int add_phone_number_to_contact(contact* c, const char* new_phone);
int delete_phone_number_from_contact(contact* c, uint64_t ind);
void delete_contact(contact* c);
void free_strings(char** strings, size_t quan);
#endif