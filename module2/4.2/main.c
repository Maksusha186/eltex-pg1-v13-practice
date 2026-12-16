#include "priority_queue.h"
#include <stdio.h>
#include <string.h>

static int expect(const char *got, const char *want, const char *test)
{
    printf("Извлечено: %s\n", got ? got : "(null)");
    if (got == NULL || strcmp(got, want) != 0)
    {
        printf("%s не пройден\n", test);
        return 0;
    }
    return 1;
}

int main(void)
{
    priority_queue *pq = pq_init(10);
    if (!pq)
    {
        printf("Ошибка создания очереди\n");
        return 1;
    }
    char test1[] = "Сообщение 1";
    char test2[] = "Сообщение 2";
    char test3[] = "Сообщение 3";
    char test4[] = "Сообщение 4";
    char test5[] = "Сообщение 5";
    char test6[] = "Сообщение 6";
    char test7[] = "Сообщение 7";

    printf("Создание 5 сообщений с разными приоритетами\n");
    pq_enqueue(pq, test1, 50);
    pq_enqueue(pq, test2, 200);
    pq_enqueue(pq, test3, 100);
    pq_enqueue(pq, test4, 190);
    pq_enqueue(pq, test5, 250);
    printf("5 сообщений создано\n\n");

    printf("1) Извлечение первого элемента (наивысший приоритет)\n");
    if (!expect(pq_dequeue(pq), test5, "Тест 1"))
    {
        pq_free(pq);
        return 1;
    }

    printf("\n2) Извлечение элемента с приоритетом 100\n");
    if (!expect(pq_dequeue_with_priority(pq, 100), test3, "Тест 2"))
    {
        pq_free(pq);
        return 1;
    }

    printf("\n3) Извлечение сообщения с приоритетом как минимум 180\n");
    if (!expect(pq_dequeue_with_min_priority(pq, 180), test2, "Тест 3"))
    {
        pq_free(pq);
        return 1;
    }

    printf("\nДобавление ещё сообщений\n");
    pq_enqueue(pq, test6, 255);
    pq_enqueue(pq, test7, 50);
    printf("2 сообщения создано\n\n");

    printf("4) Извлечение всех сообщений с приоритетом как минимум 100\n");
    char *order[] = {test6, test4};
    size_t n = sizeof(order) / sizeof(order[0]);
    for (size_t i = 0; i < n; i++)
    {
        if (!expect(pq_dequeue_with_min_priority(pq, 100), order[i], "Тест 4"))
        {
            pq_free(pq);
            return 1;
        }
    }
    if (pq_dequeue_with_min_priority(pq, 100) != NULL)
    {
        printf("Тест 4 не пройден: остались лишние элементы\n");
        pq_free(pq);
        return 1;
    }
    printf("Больше подходящих нет\n");

    printf("\n5) Извлечение оставшихся (равные приоритеты, порядок добавления)\n");
    if (!expect(pq_dequeue(pq), test1, "Тест 5"))
    {
        pq_free(pq);
        return 1;
    }
    if (!expect(pq_dequeue(pq), test7, "Тест 5"))
    {
        pq_free(pq);
        return 1;
    }

    printf("\n6) Попытка извлечь из пустой очереди\n");
    if (pq_dequeue(pq) != NULL)
    {
        printf("Тест 6 не пройден\n");
        pq_free(pq);
        return 1;
    }
    printf("Извлечено: (null)\n");

    pq_free(pq);
    printf("\nТесты пройдены успешно\n");
    return 0;
}
