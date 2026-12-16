#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <inttypes.h>
#include "phonebook.h"
#include "contact.h"
#ifdef _WIN32
#include <windows.h>
#endif
int read_str(char* buf, size_t size);
int read_u64(uint64_t* out);
void print_menu();
void print_names(const names* n);
void print_address(const address* a);
void print_contact(const contact* c);
int input_contact(contact* c);
void menu1(phonebook* pb);
void menu2(phonebook* pb);
void menu3(phonebook* pb);
void menu4(phonebook* pb);
void menu5(phonebook* pb);
void menu6(phonebook* pb);
void menu7(phonebook* pb);
void menu8(phonebook* pb);
void menu9(phonebook* pb);
void menu10(phonebook* pb);
void menu11(phonebook* pb);
void menu12(phonebook* pb);
int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    phonebook pb;
    if (init_phonebook(&pb) != 0)
    {
        fprintf(stderr, "Ошибка инициализации телефонной книги\n");
        return 1;
    }
    long choice = -1;
    do
    {
        print_menu();
        char choice_str[16];
        if (!read_str(choice_str, sizeof(choice_str)))
        {
            break;
        }
        char* end;
        choice = strtol(choice_str, &end, 10);
        if (end == choice_str || *end != '\0')
        {
            choice = -1;
        }
        switch (choice)
        {
        case 1:
            menu1(&pb);
            break;
        case 2:
            menu2(&pb);
            break;
        case 3:
            menu3(&pb);
            break;
        case 4:
            menu4(&pb);
            break;
        case 5:
            menu5(&pb);
            break;
        case 6:
            menu6(&pb);
            break;
        case 7:
            menu7(&pb);
            break;
        case 8:
            menu8(&pb);
            break;
        case 9:
            menu9(&pb);
            break;
        case 10:
            menu10(&pb);
            break;
        case 11:
            menu11(&pb);
            break;
        case 12:
            menu12(&pb);
            break;
        case 0:
            break;
        default:
            printf("Неверный выбор. Попробуйте снова.\n");
            break;
        }
    } while (choice != 0);
    delete_phonebook(&pb);
    return 0;
}
int read_str(char* buf, size_t size)
{
    if (!fgets(buf, (int)size, stdin))
    {
        buf[0] = '\0';
        return 0;
    }
    size_t len = strcspn(buf, "\r\n");
    if (buf[len] == '\0')
    {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
    }
    buf[len] = '\0';
    return 1;
}
int read_u64(uint64_t* out)
{
    char buf[32];
    char* end;
    if (!read_str(buf, sizeof(buf)))
    {
        return 0;
    }
    if (buf[0] == '\0' || buf[0] == '-')
    {
        return 0;
    }
    *out = strtoull(buf, &end, 10);
    return *end == '\0';
}
void print_menu()
{
    printf("1. Добавить контакт\n");
    printf("2. Удалить контакт\n");
    printf("3. Редактировать контакт\n");
    printf("4. Вывести все контакты\n");
    printf("5. Добавить ссылку на соцсеть\n");
    printf("6. Добавить почту\n");
    printf("7. Добавить телефон\n");
    printf("8. Удалить ссылку на соцсеть\n");
    printf("9. Удалить почту\n");
    printf("10. Удалить телефон\n");
    printf("11. Поиск по id\n");
    printf("12. Поиск по фамилии\n");
    printf("0. Выход\n");
    printf("\nВыберите действие (0-12): ");
}
void print_names(const names* n)
{
    printf("Фамилия: %s\n", n->last_name);
    printf("Имя: %s\n", n->first_name);
    if (n->middle_name[0] != '\0')
    {
        printf("Отчество: %s\n", n->middle_name);
    }
}
void print_address(const address* a)
{
    if (a->country[0] != '\0')
    {
        printf("Страна: %s\n", a->country);
    }
    if (a->city[0] != '\0')
    {
        printf("Город: %s\n", a->city);
    }
    if (a->street[0] != '\0')
    {
        printf("Улица: %s\n", a->street);
    }
    if (a->building[0] != '\0')
    {
        printf("Дом: %s\n", a->building);
    }
    if (a->flat[0] != '\0')
    {
        printf("Квартира: %s\n", a->flat);
    }
}
void print_contact(const contact* c)
{
    printf("Контакт #%" PRIu64 ":\n", c->id);
    print_names(&c->names);
    print_address(&c->address);
    if (c->workplace[0] != '\0')
    {
        printf("Место работы: %s\n", c->workplace);
    }
    if (c->position[0] != '\0')
    {
        printf("Должность: %s\n", c->position);
    }
    if (c->social_media_links_quan > 0)
    {
        printf("Соцсети:\n");
        for (size_t i = 0; i < c->social_media_links_quan; i++)
        {
            printf("  %s\n", c->social_media_links[i]);
        }
    }
    if (c->emails_quan > 0)
    {
        printf("Электронные почты:\n");
        for (size_t i = 0; i < c->emails_quan; i++)
        {
            printf("  %s\n", c->emails[i]);
        }
    }
    if (c->phone_numbers_quan > 0)
    {
        printf("Телефоны:\n");
        for (size_t i = 0; i < c->phone_numbers_quan; i++)
        {
            printf("  %s\n", c->phone_numbers[i]);
        }
    }
    printf("\n");
}
int input_contact(contact* c)
{
    printf("Введите фамилию: ");
    read_str(c->names.last_name, sizeof(c->names.last_name));
    if (c->names.last_name[0] == '\0')
    {
        fprintf(stderr, "Ошибка: фамилия обязательна для заполнения\n\n");
        return 1;
    }
    printf("Введите имя: ");
    read_str(c->names.first_name, sizeof(c->names.first_name));
    if (c->names.first_name[0] == '\0')
    {
        fprintf(stderr, "Ошибка: имя обязательно для заполнения\n\n");
        return 1;
    }
    printf("Введите отчество (необязательно): ");
    read_str(c->names.middle_name, sizeof(c->names.middle_name));
    printf("Введите страну (необязательно): ");
    read_str(c->address.country, sizeof(c->address.country));
    printf("Введите город (необязательно): ");
    read_str(c->address.city, sizeof(c->address.city));
    printf("Введите улицу (необязательно): ");
    read_str(c->address.street, sizeof(c->address.street));
    printf("Введите дом (необязательно): ");
    read_str(c->address.building, sizeof(c->address.building));
    printf("Введите квартиру (необязательно): ");
    read_str(c->address.flat, sizeof(c->address.flat));
    printf("Введите место работы (необязательно): ");
    read_str(c->workplace, sizeof(c->workplace));
    printf("Введите должность (необязательно): ");
    read_str(c->position, sizeof(c->position));
    char social_link[SOCIAL_MEDIA_LINK_SIZE + 1];
    printf("Введите ссылку на соцсеть (или пустую строку для завершения): ");
    while (read_str(social_link, sizeof(social_link)) && social_link[0] != '\0')
    {
        if (add_social_media_link_to_contact(c, social_link) != 0)
        {
            fprintf(stderr, "Ошибка добавления ссылки на соцсеть\n");
        }
        printf("Введите ссылку на соцсеть (или пустую строку для завершения): ");
    }
    char email[EMAIL_SIZE + 1];
    printf("Введите электронную почту (или пустую строку для завершения): ");
    while (read_str(email, sizeof(email)) && email[0] != '\0')
    {
        if (add_email_to_contact(c, email) != 0)
        {
            fprintf(stderr, "Ошибка добавления электронной почты\n");
        }
        printf("Введите электронную почту (или пустую строку для завершения): ");
    }
    char phone[PHONE_NUMBER_SIZE + 1];
    printf("Введите номер телефона (или пустую строку для завершения): ");
    while (read_str(phone, sizeof(phone)) && phone[0] != '\0')
    {
        if (add_phone_number_to_contact(c, phone) != 0)
        {
            fprintf(stderr, "Ошибка добавления номера телефона\n");
        }
        printf("Введите номер телефона (или пустую строку для завершения): ");
    }
    return 0;
}
void menu1(phonebook* pb)
{
    contact new_contact;
    if (init_contact(&new_contact) != 0)
    {
        fprintf(stderr, "Ошибка инициализации контакта\n\n");
        return;
    }
    int res = input_contact(&new_contact);
    if (res != 0)
    {
        delete_contact(&new_contact);
        return;
    }
    if (add_contact_to_phonebook(pb, new_contact) == 0)
    {
        printf("Контакт успешно добавлен\n\n");
    }
    else
    {
        delete_contact(&new_contact);
        fprintf(stderr, "Ошибка добавления контакта\n\n");
    }
}
void menu2(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для удаления: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    if (delete_contact_from_phonebook(pb, id) == 0)
    {
        printf("Контакт успешно удален\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка удаления контакта\n\n");
    }
}
void menu3(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для редактирования: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    printf("Форматные строки для редактирования:\n");
    printf("1.1 - фамилия, 1.2 - имя, 1.3 - отчество\n");
    printf("2.1 - страна, 2.2 - город, 2.3 - улица, 2.4 - дом, 2.5 - квартира\n");
    printf("3 - место работы, 4 - должность\n");
    printf("5.? - ссылка на соцсеть (с индексом), 6.? - электронная почта (с индексом), 7.? - телефон (с индексом)\n");
    printf("Индекс начинается с 1 и должен указывать на существующий элемент\n");
    printf("Разделитель: ;\n");
    printf("Пример: 1.1;1.2;3\n");
    char fields_to_change[256];
    printf("Введите форматную строку: ");
    read_str(fields_to_change, sizeof(fields_to_change));
    char value[SOCIAL_MEDIA_LINK_SIZE + 1];
    char* p = fields_to_change;
    while (p && *p)
    {
        char* next = strchr(p, ';');
        if (next)
        {
            *next = '\0';
            next++;
        }
        char field[16];
        strncpy(field, p, sizeof(field) - 1);
        field[sizeof(field) - 1] = '\0';
        p = next;
        if (field[0] == '\0')
        {
            continue;
        }
        printf("Новое значение для %s: ", field);
        read_str(value, sizeof(value));
        char field_copy[16];
        strcpy(field_copy, field);
        if ((!strcmp(field_copy, "1.1") || !strcmp(field_copy, "1.2")) && value[0] == '\0')
        {
            fprintf(stderr, "Поле %s обязательно для заполнения\n", field_copy);
            continue;
        }
        uint64_t old_id = c->id;
        int res = edit_contact_in_phonebook(pb, c->id, field, value);
        if (res == 0)
        {
            printf("Поле %s изменено\n", field_copy);
            if (c->id != old_id)
            {
                printf("Новый id контакта: %" PRIu64 "\n", c->id);
            }
        }
        else
        {
            fprintf(stderr, "Не удалось изменить поле %s\n", field_copy);
        }
    }
    printf("\n");
}
void menu4(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
    }
    else
    {
        for (list_node* n = pb->items.head; n != NULL; n = n->next)
        {
            print_contact((contact*)n->data);
        }
    }
}
void menu5(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для добавления ссылки: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    char link[SOCIAL_MEDIA_LINK_SIZE + 1];
    printf("Введите ссылку на соцсеть: ");
    read_str(link, sizeof(link));
    if (link[0] != '\0' && add_social_media_link_to_contact(c, link) == 0)
    {
        printf("Ссылка успешно добавлена\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка добавления ссылки\n\n");
    }
}
void menu6(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для добавления почты: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    char email[EMAIL_SIZE + 1];
    printf("Введите электронную почту: ");
    read_str(email, sizeof(email));
    if (email[0] != '\0' && add_email_to_contact(c, email) == 0)
    {
        printf("Почта успешно добавлена\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка добавления почты\n\n");
    }
}
void menu7(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для добавления телефона: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    char phone[PHONE_NUMBER_SIZE + 1];
    printf("Введите номер телефона: ");
    read_str(phone, sizeof(phone));
    if (phone[0] != '\0' && add_phone_number_to_contact(c, phone) == 0)
    {
        printf("Телефон успешно добавлен\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка добавления телефона\n\n");
    }
}
void menu8(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для удаления ссылки: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    if (c->social_media_links_quan == 0)
    {
        printf("Нет ссылок для удаления\n\n");
        return;
    }
    printf("Введите индекс ссылки для удаления (0-%zu): ", c->social_media_links_quan - 1);
    uint64_t link_index;
    if (!read_u64(&link_index))
    {
        fprintf(stderr, "Некорректный индекс\n\n");
        return;
    }
    if (delete_social_media_link_from_contact(c, link_index) == 0)
    {
        printf("Ссылка успешно удалена\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка удаления ссылки\n\n");
    }
}
void menu9(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для удаления почты: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    if (c->emails_quan == 0)
    {
        printf("Нет почт для удаления\n\n");
        return;
    }
    printf("Введите индекс почты для удаления (0-%zu): ", c->emails_quan - 1);
    uint64_t email_index;
    if (!read_u64(&email_index))
    {
        fprintf(stderr, "Некорректный индекс\n\n");
        return;
    }
    if (delete_email_from_contact(c, email_index) == 0)
    {
        printf("Почта успешно удалена\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка удаления почты\n\n");
    }
}
void menu10(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для удаления телефона: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
        return;
    }
    if (c->phone_numbers_quan == 0)
    {
        printf("Нет телефонов для удаления\n\n");
        return;
    }
    printf("Введите индекс телефона для удаления (0-%zu): ", c->phone_numbers_quan - 1);
    uint64_t phone_index;
    if (!read_u64(&phone_index))
    {
        fprintf(stderr, "Некорректный индекс\n\n");
        return;
    }
    if (delete_phone_number_from_contact(c, phone_index) == 0)
    {
        printf("Телефон успешно удален\n\n");
    }
    else
    {
        fprintf(stderr, "Ошибка удаления телефона\n\n");
    }
}
void menu11(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите id контакта для поиска: ");
    uint64_t id;
    if (!read_u64(&id))
    {
        fprintf(stderr, "Некорректный id\n\n");
        return;
    }
    contact* c = find_by_id(pb, id);
    if (c == NULL)
    {
        printf("Контакт не найден\n\n");
    }
    else
    {
        printf("Найден контакт:\n");
        print_contact(c);
    }
}
void menu12(phonebook* pb)
{
    if (pb->contacts_quan == 0)
    {
        printf("Телефонная книга пуста\n\n");
        return;
    }
    printf("Введите фамилию контакта для поиска: ");
    char last_name[LAST_NAME_LENGTH + 1];
    read_str(last_name, sizeof(last_name));
    uint64_t count;
    contact** cs = find_by_last_name(pb, last_name, &count);
    if (cs == NULL)
    {
        printf("Контакты не найдены\n\n");
    }
    else
    {
        printf("Найдены контакты:\n");
        for (uint64_t i = 0; i < count; i++)
        {
            print_contact(cs[i]);
        }
        free(cs);
    }
}