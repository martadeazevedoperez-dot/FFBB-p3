
#include "utils.h"
#include <limits.h>

/* Cambia la extension del fichero por .idx */
void replaceExtensionByIdx(const char *fileName, char *indexName)
{
    char *dot;
    char *slash;

    if (fileName == NULL || indexName == NULL)
        return;

    strcpy(indexName, fileName);

    dot = strrchr(indexName, '.');
    slash = strrchr(indexName, '/');

    /* Solo quitamos la extension si esta despues de la ultima barra */
    if (dot != NULL && (slash == NULL || dot > slash))
        *dot = '\0';

    strcat(indexName, ".idx");
}


/* Crea la tabla y su fichero de indice */
bool createTable(const char *tableName)
{
    FILE *f;
    int deleted = NO_DELETED_REGISTERS;
    char indexName[INDEX_NAME_SIZE];

    if (tableName == NULL)
        return false;

    /* Comprobamos si la tabla ya existe */
    f = fopen(tableName, "rb");

    if (f == NULL) {
        /* Si no existe, la creamos */
        f = fopen(tableName, "wb");

        if (f == NULL)
            return false;

        /* Escribimos la cabecera */
        if (fwrite(&deleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        if (fclose(f) != 0)
            return false;
    }
    else {
        fclose(f);
    }

    /* Obtenemos el nombre del fichero de indice */
    replaceExtensionByIdx(tableName, indexName);

    /* Creamos el indice */
    if (!createIndex(indexName))
        return false;

    return true;
}


/* Crea el fichero de indice */
bool createIndex(const char *indexName)
{
    FILE *f;
    int header[2];

    if (indexName == NULL)
        return false;

    /* Si ya existe, no lo volvemos a crear */
    f = fopen(indexName, "rb");

    if (f != NULL) {
        fclose(f);
        return true;
    }

    f = fopen(indexName, "wb");

    if (f == NULL)
        return false;

    /* Raiz y primer nodo borrado empiezan en -1 */
    header[0] = NO_DELETED_REGISTERS;
    header[1] = NO_DELETED_REGISTERS;

    if (fwrite(header, sizeof(int), 2, f) != 2) {
        fclose(f);
        return false;
    }

    if (fclose(f) != 0)
        return false;

    return true;
}


/* Imprime recursivamente un nodo y sus hijos */
void printnode(size_t _level, size_t level, FILE *indexFileHandler,
               int node_id, char side)
{
    Node node;
    size_t i;
    long position;

    if (node_id == NO_DELETED_REGISTERS || _level > level)
        return;

    /* Calculamos la posicion del nodo en el fichero */
    position = INDEX_HEADER_SIZE + (long) node_id * sizeof(Node);

    if (fseek(indexFileHandler, position, SEEK_SET) != 0)
        return;

    if (fread(&node, sizeof(Node), 1, indexFileHandler) != 1)
        return;

    /* La raiz no lleva l ni r */
    if (_level > 0) {
        for (i = 0; i < 4 * _level - 3; i++)
            printf(" ");

        printf("%c ", side);
    }

    printf("%.*s (%d): %d\n",
           PK_SIZE, node.book_id, node_id, node.offset);

    /* Recorrido en preorden: primero izquierda y despues derecha */
    printnode(_level + 1, level, indexFileHandler, node.left, 'l');
    printnode(_level + 1, level, indexFileHandler, node.right, 'r');
}


/* Imprime el arbol del indice */
void printTree(size_t level, const char *indexName)
{
    FILE *f;
    int root;

    if (indexName == NULL)
        return;

    f = fopen(indexName, "rb");

    if (f == NULL)
        return;

    /* Leemos la raiz de la cabecera */
    if (fread(&root, sizeof(int), 1, f) != 1) {
        fclose(f);
        return;
    }

    /* Si la raiz es -1, el arbol esta vacio */
    if (root == NO_DELETED_REGISTERS) {
        printf("Tree is empty\n");
    }
    else {
        printnode(0, level, f, root, '\0');
    }

    fclose(f);
}


/* Busca una clave en el arbol */
bool findKey(const char *book_id, const char *indexName,
             int *nodeIDOrDataOffset)
{
    FILE *f;
    int root;
    int firstDeleted;
    int nodeID;
    int lastNodeID;
    int comparison;
    long position;
    Node node;

    if (book_id == NULL || indexName == NULL ||
        nodeIDOrDataOffset == NULL)
        return false;

    *nodeIDOrDataOffset = NO_DELETED_REGISTERS;

    f = fopen(indexName, "rb");

    if (f == NULL)
        return false;

    /* Leemos la cabecera */
    if (fread(&root, sizeof(int), 1, f) != 1 ||
        fread(&firstDeleted, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    nodeID = root;
    lastNodeID = NO_DELETED_REGISTERS;

    /* Recorremos el arbol */
    while (nodeID != NO_DELETED_REGISTERS) {

        if (nodeID < 0) {
            fclose(f);
            return false;
        }

        lastNodeID = nodeID;

        /* Calculamos donde empieza el nodo */
        position = INDEX_HEADER_SIZE + (long) nodeID * sizeof(Node);

        if (fseek(f, position, SEEK_SET) != 0) {
            fclose(f);
            return false;
        }

        if (fread(&node, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }

        /* Comparamos las claves */
        comparison = memcmp(book_id, node.book_id, PK_SIZE);

        if (comparison == 0) {
            /* Hemos encontrado el libro */
            *nodeIDOrDataOffset = node.offset;
            fclose(f);
            return true;
        }

        if (comparison < 0)
            nodeID = node.left;
        else
            nodeID = node.right;
    }

    /* No se ha encontrado: devolvemos el ultimo nodo visitado */
    *nodeIDOrDataOffset = lastNodeID;

    fclose(f);
    return false;
}


/* Inserta un nuevo nodo en el arbol */
bool addIndexEntry(char *book_id, int bookOffset, const char *indexName)
{
    FILE *f;
    int header[2];
    int parent;
    int newID;
    int nextDeleted;
    int comparison;
    long size;
    long position;
    Node node;
    Node parentNode;

    if (book_id == NULL || indexName == NULL)
        return false;

    /* Buscamos la clave para comprobar que no existe */
    if (findKey(book_id, indexName, &parent))
        return false;

    f = fopen(indexName, "rb+");
    if (f == NULL)
        return false;

    /* Leemos la cabecera */
    if (fread(header, sizeof(int), 2, f) != 2) {
        fclose(f);
        return false;
    }

    /* Comprobamos si hay nodos borrados */
    if (header[1] != NO_DELETED_REGISTERS) {
        newID = header[1];

        position = INDEX_HEADER_SIZE + (long) newID * sizeof(Node);

        /* Leemos el siguiente nodo borrado (campo left) */
        if (fseek(f, position + PK_SIZE, SEEK_SET) != 0 ||
            fread(&nextDeleted, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        header[1] = nextDeleted;
    }
    else {
        /* Si no hay nodos borrados, añadimos al final */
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

    /* Preparamos el nuevo nodo */
    memcpy(node.book_id, book_id, PK_SIZE);
    node.left = NO_DELETED_REGISTERS;
    node.right = NO_DELETED_REGISTERS;
    node.parent = parent;
    node.offset = bookOffset;

    /* Escribimos el nuevo nodo */
    position = INDEX_HEADER_SIZE + (long) newID * sizeof(Node);

    if (fseek(f, position, SEEK_SET) != 0 ||
        fwrite(&node, sizeof(Node), 1, f) != 1) {
        fclose(f);
        return false;
    }

    /* Si no tiene padre, el nuevo nodo es la raiz */
    if (parent == NO_DELETED_REGISTERS) {
        header[0] = newID;
    }
    else {
        /* Leemos el nodo padre */
        position = INDEX_HEADER_SIZE + (long) parent * sizeof(Node);

        if (fseek(f, position, SEEK_SET) != 0 ||
            fread(&parentNode, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }

        comparison = memcmp(book_id, parentNode.book_id, PK_SIZE);

        if (comparison < 0)
            parentNode.left = newID;
        else
            parentNode.right = newID;

        /* Actualizamos el nodo padre */
        if (fseek(f, position, SEEK_SET) != 0 ||
            fwrite(&parentNode, sizeof(Node), 1, f) != 1) {
            fclose(f);
            return false;
        }
    }

    /* Actualizamos la cabecera del indice */
    if (fseek(f, 0, SEEK_SET) != 0 ||
        fwrite(header, sizeof(int), 2, f) != 2) {
        fclose(f);
        return false;
    }

    if (fclose(f) != 0)
        return false;

    return true;
}


/* Inserta un libro en la tabla y en el indice */
bool addTableEntry(Book *book, const char *dataName,
                   const char *indexName)
{
    FILE *f;
    int nodeIDOrDataOffset;
    int firstDeleted;
    int currentDeleted;
    int previousDeleted;
    int nextDeleted;
    int oldTitleLen;
    int lenTitle;
    int bookOffset;
    long position;
    long fileSize;

    if (book == NULL || dataName == NULL ||
        indexName == NULL || book->title == NULL)
        return false;

    /* Comprobamos si el libro ya existe */
    if (findKey(book->book_id, indexName, &nodeIDOrDataOffset))
        return false;

    lenTitle = (int) strlen(book->title);

    if ((size_t) lenTitle != strlen(book->title))
        return false;

    book->title_len = (size_t) lenTitle;

    f = fopen(dataName, "rb+");

    if (f == NULL)
        return false;

    /* Leemos la cabecera de la tabla */
    if (fread(&firstDeleted, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    bookOffset = NO_DELETED_REGISTERS;
    currentDeleted = firstDeleted;
    previousDeleted = NO_DELETED_REGISTERS;

    /* Recorremos la lista de registros borrados hasta encontrar uno con espacio suficiente.*/
    while (currentDeleted != NO_DELETED_REGISTERS) {

        position = currentDeleted;

        if (fseek(f, position, SEEK_SET) != 0 ||
            fread(&nextDeleted, sizeof(int), 1, f) != 1 ||
            fread(&oldTitleLen, sizeof(int), 1, f) != 1) {
            fclose(f);
            return false;
        }

        /* Comprobamos si el hueco tiene espacio suficiente */
        if (lenTitle <= oldTitleLen) {

            bookOffset = currentDeleted;

            /*Quitamos el registro reutilizado de la lista de registros borrados.*/
            if (previousDeleted == NO_DELETED_REGISTERS) {

                /* Era el primer registro de la lista */
                if (fseek(f, 0, SEEK_SET) != 0 ||
                    fwrite(&nextDeleted, sizeof(int), 1, f) != 1) {
                    fclose(f);
                    return false;
                }

            } else {

                /* Era un registro intermedio o final */
                if (fseek(f, previousDeleted, SEEK_SET) != 0 ||
                    fwrite(&nextDeleted, sizeof(int), 1, f) != 1) {
                    fclose(f);
                    return false;
                }
            }

            break;
        }

        /* Pasamos al siguiente registro borrado */
        previousDeleted = currentDeleted;
        currentDeleted = nextDeleted;
    }

    /* Si no hay ningun hueco suficiente, escribimos al final */
    if (bookOffset == NO_DELETED_REGISTERS) {

        if (fseek(f, 0, SEEK_END) != 0) {
            fclose(f);
            return false;
        }

        fileSize = ftell(f);

        if (fileSize < DATA_HEADER_SIZE || fileSize > INT_MAX) {
            fclose(f);
            return false;
        }

        bookOffset = (int) fileSize;
    }

    /* Nos colocamos en el comienzo del registro */
    if (fseek(f, bookOffset, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    /* Escribimos la clave */
    if (fwrite(book->book_id, sizeof(char), PK_SIZE, f) != PK_SIZE) {
        fclose(f);
        return false;
    }

    /* Escribimos la longitud del titulo */
    if (fwrite(&lenTitle, sizeof(int), 1, f) != 1) {
        fclose(f);
        return false;
    }

    /* Escribimos el titulo */
    if (fwrite(book->title, sizeof(char), (size_t) lenTitle, f)
        != (size_t) lenTitle) {
        fclose(f);
        return false;
    }

    if (fclose(f) != 0)
        return false;

    /* Añadimos el libro al indice */
    if (!addIndexEntry(book->book_id, bookOffset, indexName))
        return false;

    return true;
}
