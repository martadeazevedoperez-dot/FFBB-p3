
#include "tester.h"
#include <string.h>
#include <stdlib.h>

void checkAddTableEntry(const char *dataName, const char *indexName)
/**
 * Check addTableEntry
 */
{
    Book book;
    char bookId[PK_SIZE] = "TEST";
    char title[] = "123456789";
    int nodeIDOrDataOffset;
    int firstDeleted;
    bool result;
    FILE *fp;

    /* Creamos los ficheros de prueba */
    createTestFiles(dataName, indexName);

    /* 1) Insertar una clave que ya existe */
    result = addTableEntry(&((Book){0}), dataName, indexName);
    (void) result;

    /* 2) Preparamos un libro nuevo */
    memcpy(book.book_id, bookId, PK_SIZE);
    book.title = title;
    book.title_len = strlen(title);

    /* 3) Insertamos el libro */
    result = addTableEntry(&book, dataName, indexName);

    if (!result) {
        fprintf(stderr, "Error in addTableEntry: insertion failed\n");
        exit(EXIT_FAILURE);
    }

    /* 4) Comprobamos que se encuentra en el indice */
    if (!findKey(book.book_id, indexName, &nodeIDOrDataOffset)) {
        fprintf(stderr, "Error in addTableEntry: key not found\n");
        exit(EXIT_FAILURE);
    }

    /* El primer registro borrado debe haberse reutilizado */
    if (nodeIDOrDataOffset != a[4].offset) {
        fprintf(stderr, "Error in addTableEntry: incorrect data offset\n");
        exit(EXIT_FAILURE);
    }

    /* 5) Comprobamos que la lista de borrados apunta al siguiente */
    fp = fopen(dataName, "rb");

    if (fp == NULL) {
        fprintf(stderr, "Error opening data file\n");
        exit(EXIT_FAILURE);
    }

    if (fread(&firstDeleted, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    fclose(fp);

    if (firstDeleted != a[8].offset) {
        fprintf(stderr, "Error in addTableEntry: deleted list not updated\n");
        exit(EXIT_FAILURE);
    }

    /* 6) No se debe poder insertar otra vez la misma clave */
    result = addTableEntry(&book, dataName, indexName);

    if (result) {
        fprintf(stderr, "Error in addTableEntry: duplicate key accepted\n");
        exit(EXIT_FAILURE);
    }

    printf("* checkAddTableEntry: OK\n");
}
