
#include "utils.h"
#include <stdio.h>
#include <string.h>

/* Lee una linea introducida por teclado */
static int readLine(char *buffer, size_t size)
{
    if (fgets(buffer, (int) size, stdin) == NULL)
        return 0;

    buffer[strcspn(buffer, "\n")] = '\0';

    return 1;
}

int main(void)
{
    char command[20];
    char tableName[INDEX_NAME_SIZE];
    char indexName[INDEX_NAME_SIZE];
    char newTableName[INDEX_NAME_SIZE];
    char newIndexName[INDEX_NAME_SIZE];
    char bookId[PK_SIZE + 1];
    char title[1024];

    Book book;
    int tableSelected = 0;

    printf("Database management system\n");

    while (1) {

        printf("\nCommand (use, insert, print, exit): ");

        if (!readLine(command, sizeof(command)))
            break;

        /* Seleccionar una tabla */
        if (strcmp(command, "use") == 0) {

            printf("Table name: ");

            if (!readLine(newTableName, sizeof(newTableName)))
                break;

            if (newTableName[0] == '\0') {
                printf("Error: table name cannot be empty\n");
                continue;
            }

            if (!createTable(newTableName)) {
                printf("Error creating table\n");
                continue;
            }

            replaceExtensionByIdx(newTableName, newIndexName);

            strcpy(tableName, newTableName);
            strcpy(indexName, newIndexName);

            tableSelected = 1;

            printf("Using table: %s\n", tableName);
        }

        /* Insertar un libro */
        else if (strcmp(command, "insert") == 0) {

            if (!tableSelected) {
                printf("Error: select a table first using 'use'\n");
                continue;
            }

            printf("Book ID (4 characters): ");

            if (!readLine(bookId, sizeof(bookId)))
                break;

            if (strlen(bookId) != PK_SIZE) {
                printf("Error: book ID must have 4 characters\n");
                continue;
            }

            printf("Book title: ");

            if (!readLine(title, sizeof(title)))
                break;

            if (title[0] == '\0') {
                printf("Error: title cannot be empty\n");
                continue;
            }

            memcpy(book.book_id, bookId, PK_SIZE);
            book.title = title;
            book.title_len = strlen(title);

            if (!addTableEntry(&book, tableName, indexName)) {
                printf("Error inserting book\n");
            } else {
                printf("Book inserted successfully\n");
            }
        }

        /* Mostrar el arbol */
        else if (strcmp(command, "print") == 0) {

            if (!tableSelected) {
                printf("Error: select a table first using 'use'\n");
                continue;
            }

            printTree((size_t) -1, indexName);
        }

        /* Salir del programa */
        else if (strcmp(command, "exit") == 0) {
            break;
        }

        else {
            printf("Unknown command\n");
        }
    }

    printf("Exiting program\n");

    return 0;
}
