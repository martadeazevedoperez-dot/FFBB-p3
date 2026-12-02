#include "utils.h"

int no_deleted_registers = NO_DELETED_REGISTERS;

void replaceExtensionByIdx(const char * fileName, char * indexName){
    int i;

    strcpy(indexName, fileName);

    for ( i = 0; indexName[i] != '\0'; i++)
    {
        if (indexName[i] == '.')
        {
            indexName[i]='\0';
            break;
        }
    }

    trcat(indexName, ".idx");
}

bool createTable(const char * tableName) {
    FILE *f;
    int deleted = -1;
    char indexname[INDEX_NAME_SIZE];

    /*abre fichero datos*/
    f=fopen(tableName, "rb");

    /*si no, lo crea, con cabezera -1 que indica que está vacio*/
    if(!f) {
        f=fopen(tableName, "wb");
        if (!f)
            return false;

        if (fwrite(&deleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }
        fclose(f);
    }
    else
        fclose(f);

    /*aqui crea nombre fichero indice*/
    replaceExtensionByIdx(tableName, indexname);

    /*si es necesario crea el indice*/
    if (!createIndex(indexname))
    {
        return false;
    }

    return true;
}

bool createIndex(const char *indexName) {
    FILE *f;
    int header[2];

    if(!indexName){
	    return false;
    }

    f = fopen(indexName, "rb");
    if(f){
	    fclose(f);
	    return true;
    }

    f = fopen(indexName, "wb");
    if(!f){
	    return false;
    }

    header[0] = NO_DELETED_REGISTERS;
    header[1] = NO_DELETED_REGISTERS;
    
    if(fwrite(header, sizeof(int), 2, f) != 2){
	    fclose(f);
	    return false;
    }

    if(fclose(f) != 0){
	    return false;
    }


    return true;
}

void printnode(size_t _level, size_t level, FILE * indexFileHandler, int node_id, char side) {
    Node node;
    size_t i;

    if (node_id == NO_DELETED_REGISTERS || _level > level)
        return;

    if (fseek(indexFileHandler, INDEX_HEADER_SIZE + (long) node_id * sizeof(Node), SEEK_SET) != 0 ||
        fread(&node, sizeof(Node), 1, indexFileHandler) != 1)
        return;

    if (_level > 0) {
        for (i = 0; i < 4 * _level - 3; i++)
            printf(" ");
        printf("%c ", side);
    }

    printf("%.*s (%d): %d\n", PK_SIZE, node.book_id, node_id, node.offset);

    printnode(_level + 1, level, indexFileHandler, node.left, 'l');
    printnode(_level + 1, level, indexFileHandler, node.right, 'r');
}

void printTree(size_t level, const char * indexName)
{
    FILE *f;
    int root;
    int deleted;

    f=fopen(indexName, "rb");
    if (!f)
        return;
        
    /*obtiene del indice la cabecera*/
    if(fread(&root, sizeof(int), 1, f) != 1){
        fclose(f);
        return;
    }
    if(fread(&deleted, sizeof(int), 1, f) != 1){
        fclose(f);
        return;
    }

    /*si esta vacio no imprime nada*/
    if (root == -1)
    {
        fclose(f);
        return;
    }
    else /*sino imprime nodos*/
    {
        printnode(0 , level, f, root, NULL);
        fclose(f);
    }
    
}

bool findKey(const char *book_id, const char *indexName,
             int *nodeIDOrDataOffset)
{
    FILE *f;
    int root;
    int firstDeleted;
    int nodeID;
    int lastNodeID;
    int i;
    int comparison;
    Node node;

    if (!book_id || !indexName || !nodeIDOrDataOffset)
        return false;

    *nodeIDOrDataOffset = NO_DELETED_REGISTERS;

    f = fopen(indexName, "rb");
    if (!f)
        return false;

    /* Leemos la cabecera */
    if (fread(&root, sizeof(int), 1, f) != 1 ||
        fread(&firstDeleted, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    nodeID = root;
    lastNodeID = NO_DELETED_REGISTERS;

    /* Buscamos mientras haya nodos que visitar */
    while (nodeID != NO_DELETED_REGISTERS) {

        if (nodeID < 0) {
            fclose(f);
            return false;
        }

        lastNodeID = nodeID;

        /* Volvemos al principio del fichero */
        rewind(f);

        /* Saltamos la cabecera */
        if (fread(&root, sizeof(int), 1, f) != 1 ||
            fread(&firstDeleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        /* Leemos hasta llegar al nodo */
        for (i = 0; i <= nodeID; i++) {
            if (fread(&node, sizeof(Node), 1, f) != 1) {
                fclose(f);
                return false;
            }
        }

        /* Comparamos las claves */
        comparison = 0;
        i = 0;

        while (i < PK_SIZE && comparison == 0) {
            if (book_id[i] < node.book_id[i])
                comparison = -1;
            else if (book_id[i] > node.book_id[i])
                comparison = 1;

            i++;
        }

        /* Hemos encontrado la clave */
        if (comparison == 0) {
            *nodeIDOrDataOffset = node.offset;
            fclose(f);
            return true;
        }

        /* Elegimos el siguiente nodo */
        if (comparison < 0)
            nodeID = node.left;
        else
            nodeID = node.right;
    }

    /* No hemos encontrado la clave */
    *nodeIDOrDataOffset = lastNodeID;

    fclose(f);
    return false;
}

bool addIndexEntry(char * book_id,  int bookOffset, char const * indexName) {
    FILE *f;
    int header[2];
    int parent;
    int newID;
    int i;
    long size;
    Node node;
    Node other;

    if (!book_id || !indexName)
        return false;

    if (findKey(book_id, indexName, &parent))
        return false;

    f = fopen(indexName, "rb+");
    if (!f)
        return false;

    if (fread(header, sizeof(int), 2, f) != 2) {
        fclose(f);
        return false;
    }

    if (parent == NO_DELETED_REGISTERS && header[0] != NO_DELETED_REGISTERS) {
        fclose(f);
        return false;
    }

    if (header[1] != NO_DELETED_REGISTERS) {
        newID = header[1];
        if (fseek(f, INDEX_HEADER_SIZE + (long) newID * sizeof(Node), SEEK_SET) != 0 ||
            fread(&other, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }
        header[1] = other.left;
    } else {
        if (fseek(f, 0, SEEK_END) != 0) {
            fclose(f);
            return false;
        }
        size = ftell(f);
        if (size < INDEX_HEADER_SIZE) {
            fclose(f);
            return false;
        }
        newID = (int) ((size - INDEX_HEADER_SIZE) / sizeof(Node));
    }

    for (i = 0; i < PK_SIZE; i++)
        node.book_id[i] = book_id[i];
    node.left = NO_DELETED_REGISTERS;
    node.right = NO_DELETED_REGISTERS;
    node.parent = parent;
    node.offset = bookOffset;

    if (fseek(f, INDEX_HEADER_SIZE + (long) newID * sizeof(Node), SEEK_SET) != 0 ||
        fwrite(&node, sizeof(Node), 1, f) != 1) {
        fclose(f);
        return false;
    }

    if (parent == NO_DELETED_REGISTERS) {
        header[0] = newID;
    } else {
        if (fseek(f, INDEX_HEADER_SIZE + (long) parent * sizeof(Node), SEEK_SET) != 0 ||
            fread(&other, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }

        i = 0;
        while (i < PK_SIZE - 1 && book_id[i] == other.book_id[i])
            i++;

        if (book_id[i] < other.book_id[i])
            other.left = newID;
        else
            other.right = newID;

        if (fseek(f, INDEX_HEADER_SIZE + (long) parent * sizeof(Node), SEEK_SET) != 0 ||
            fwrite(&other, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }
    }

    if (fseek(f, 0, SEEK_SET) != 0 ||
        fwrite(header, sizeof(int), 2, f) != 2) {
        fclose(f);
        return false;
    }

    return fclose(f) == 0;
}

bool addTableEntry(Book *book, const char *dataName,
                   const char *indexName)
{
    FILE *f;
    int nodeIDOrDataOffset;
    int firstDeleted;
    int nextDeleted;
    int lenTitle;
    int bookOffset;
    char c;
    int i;

    if (!book || !dataName || !indexName || !book->title)
        return false;

    /* Comprobamos si el libro ya existe */
    if (findKey(book->book_id, indexName, &nodeIDOrDataOffset))
        return false;

    lenTitle = (int) strlen(book->title);
    book->title_len = (size_t) lenTitle;

    /* Abrimos el fichero de datos */
    f = fopen(dataName, "rb+");
    if (!f)
        return false;

    /* Leemos la cabecera */
    if (fread(&firstDeleted, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    /* Si hay registros borrados */
    if (firstDeleted != NO_DELETED_REGISTERS) {

        bookOffset = firstDeleted;

        /* Llegamos al primer registro borrado */
        rewind(f);

        for (i = 0; i < bookOffset; i++) {
            if (fread(&c, sizeof(char), 1, f) != 1) {
                fclose(f);
                return false;
            }
        }

        /* Leemos el siguiente registro borrado */
        if (fread(&nextDeleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        /* Actualizamos la cabecera */
        rewind(f);

        if (fwrite(&nextDeleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

    } else {

        /* Si no hay registros borrados, calculamos el final */
        bookOffset = sizeof(int);

        rewind(f);

        if (fread(&firstDeleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        while (fread(&c, sizeof(char), 1, f) == 1)
            bookOffset++;
    }

    /* Nos situamos donde vamos a escribir */
    rewind(f);

    for (i = 0; i < bookOffset; i++) {
        if (fread(&c, sizeof(char), 1, f) != 1) {
            fclose(f);
            return false;
        }
    }

    /* Escribimos el identificador */
    if (fwrite(book->book_id, sizeof(char), PK_SIZE, f) != PK_SIZE) {
        fclose(f);
        return false;
    }

    /* Escribimos la longitud del título */
    if (fwrite(&lenTitle, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    /* Escribimos el título */
    if (fwrite(book->title, sizeof(char), (size_t) lenTitle, f)
        != (size_t) lenTitle) {
        fclose(f);
        return false;
    }

    fclose(f);

    /* Añadir la entrada al índice */
    /* Se completará cuando esté implementada addIndexEntry */

    return true;
}