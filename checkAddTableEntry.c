

#include "tester.h"
#include <string.h>
#include <stdlib.h>

/* Cambia la longitud del titulo de un registro borrado */
static void setDeletedTitleLength(const char *dataName,
                                  int offset, int length)
{
    FILE *fp;

    fp = fopen(dataName, "rb+");

    if (fp == NULL) {
        fprintf(stderr, "Error opening data file\n");
        exit(EXIT_FAILURE);
    }

    if (fseek(fp, offset + sizeof(int), SEEK_SET) != 0 ||
        fwrite(&length, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    fclose(fp);
}

/* Lee un entero de una posicion del fichero */
static int readIntAt(const char *dataName, int offset)
{
    FILE *fp;
    int value;

    fp = fopen(dataName, "rb");

    if (fp == NULL) {
        fprintf(stderr, "Error opening data file\n");
        exit(EXIT_FAILURE);
    }

    if (fseek(fp, offset, SEEK_SET) != 0 ||
        fread(&value, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    fclose(fp);
    return value;
}

/* Obtiene el tamano actual del fichero */
static long getFileSize(const char *dataName)
{
    FILE *fp;
    long size;

    fp = fopen(dataName, "rb");

    if (fp == NULL) {
        fprintf(stderr, "Error opening data file\n");
        exit(EXIT_FAILURE);
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    size = ftell(fp);
    fclose(fp);

    return size;
}

/* Cambia la cabecera de la lista de registros borrados */
static void setFirstDeleted(const char *dataName, int offset)
{
    FILE *fp;

    fp = fopen(dataName, "rb+");

    if (fp == NULL) {
        fprintf(stderr, "Error opening data file\n");
        exit(EXIT_FAILURE);
    }

    if (fwrite(&offset, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    fclose(fp);
}

void checkAddTableEntry(const char *dataName, const char *indexName)
{
    Book book;
    char title[] = "123456789";
    char shortTitle[] = "12345";
    char longTitle[] = "12345678901234567890";
    int nodeIDOrDataOffset;
    int firstDeleted;
    bool result;
    long expectedOffset;

    /* caso 1: reutilizar el primer registro borrado */
    createTestFiles(dataName, indexName);

    memcpy(book.book_id, "TEST", PK_SIZE);
    book.title = title;
    book.title_len = strlen(title);

    result = addTableEntry(&book, dataName, indexName);
    if (!result) {
        fprintf(stderr, "Error: insertion failed\n");
        exit(EXIT_FAILURE);
    }

    if (!findKey(book.book_id, indexName, &nodeIDOrDataOffset) ||
        nodeIDOrDataOffset != a[4].offset) {
        fprintf(stderr, "Error: first deleted record not reused\n");
        exit(EXIT_FAILURE);
    }

    firstDeleted = readIntAt(dataName, 0);
    if (firstDeleted != a[8].offset) {
        fprintf(stderr, "Error: deleted list not updated\n");
        exit(EXIT_FAILURE);
    }

    result = addTableEntry(&book, dataName, indexName);
    if (result) {
        fprintf(stderr, "Error: duplicate key accepted\n");
        exit(EXIT_FAILURE);
    }

    /* caso 2: no hay registros borrados, insertar al final */
    createTestFiles(dataName, indexName);

    setFirstDeleted(dataName, NO_DELETED_REGISTERS);
    expectedOffset = getFileSize(dataName);

    memcpy(book.book_id, "TST2", PK_SIZE);
    book.title = title;
    book.title_len = strlen(title);

    result = addTableEntry(&book, dataName, indexName);

    if (!result ||
        !findKey(book.book_id, indexName, &nodeIDOrDataOffset) ||
        nodeIDOrDataOffset != expectedOffset) {
        fprintf(stderr, "Error: insertion at end failed\n");
        exit(EXIT_FAILURE);
    }

    if (readIntAt(dataName, 0) != NO_DELETED_REGISTERS) {
        fprintf(stderr, "Error: deleted list should be empty\n");
        exit(EXIT_FAILURE);
    }

    /* caso 3: el primer hueco no sirve, pero el segundo si */
    createTestFiles(dataName, indexName);

    setDeletedTitleLength(dataName, a[4].offset, 0);

    memcpy(book.book_id, "TST3", PK_SIZE);
    book.title = title;
    book.title_len = strlen(title);

    result = addTableEntry(&book, dataName, indexName);

    if (!result ||
        !findKey(book.book_id, indexName, &nodeIDOrDataOffset) ||
        nodeIDOrDataOffset != a[8].offset) {
        fprintf(stderr, "Error: second deleted record not reused\n");
        exit(EXIT_FAILURE);
    }

    if (readIntAt(dataName, 0) != a[4].offset ||
        readIntAt(dataName, a[4].offset) != NO_DELETED_REGISTERS) {
        fprintf(stderr, "Error: deleted chain not updated correctly\n");
        exit(EXIT_FAILURE);
    }

    /* caso 4: ningun hueco sirve, insertar al final */
    createTestFiles(dataName, indexName);

    setDeletedTitleLength(dataName, a[4].offset, 0);
    setDeletedTitleLength(dataName, a[8].offset, 0);

    expectedOffset = getFileSize(dataName);

    memcpy(book.book_id, "TST4", PK_SIZE);
    book.title = longTitle;
    book.title_len = strlen(longTitle);

    result = addTableEntry(&book, dataName, indexName);

    if (!result ||
        !findKey(book.book_id, indexName, &nodeIDOrDataOffset) ||
        nodeIDOrDataOffset != expectedOffset) {
        fprintf(stderr, "Error: insertion at end when no space available failed\n");
        exit(EXIT_FAILURE);
    }

    if (readIntAt(dataName, 0) != a[4].offset) {
        fprintf(stderr, "Error: deleted list changed unexpectedly\n");
        exit(EXIT_FAILURE);
    }

    /* caso 5: reutilizar un hueco parcialmente */
    createTestFiles(dataName, indexName);

    memcpy(book.book_id, "TST5", PK_SIZE);
    book.title = shortTitle;
    book.title_len = strlen(shortTitle);

    result = addTableEntry(&book, dataName, indexName);

    if (!result ||
        !findKey(book.book_id, indexName, &nodeIDOrDataOffset) ||
        nodeIDOrDataOffset != a[4].offset) {
        fprintf(stderr, "Error: partial reuse failed\n");
        exit(EXIT_FAILURE);
    }

    if (readIntAt(dataName, a[4].offset + PK_SIZE) !=
        (int) strlen(shortTitle)) {
        fprintf(stderr, "Error: title length not updated\n");
        exit(EXIT_FAILURE);
    }

    printf("* checkAddTableEntry: OK\n");
}
