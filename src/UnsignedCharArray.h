#ifndef _CHAR_ARRAY_H_
#define _CHAR_ARRAY_H_

typedef struct {
    unsigned char* array;
    size_t used;
    size_t size;
} UnsignedCharArray;

static void initUnsignedCharArray(UnsignedCharArray* a, size_t initialSize) {
    a->array = (unsigned char*)malloc(initialSize * sizeof(unsigned char));
    a->used = 0;
    a->size = initialSize;
}

/* If the memory runs out, the array is freed and set to NULL, and later inserts do nothing. */
static void insertUnsignedCharArray(UnsignedCharArray* a, unsigned char element) {
    if (a->array == NULL) {
        return;
    }
    // a->used is the number of used entries, because a->array[a->used++] updates a->used only *after* the array has been accessed.
    // Therefore a->used can go up to a->size 
    if (a->used == a->size) {
        // The length is returned to C# as int32_t
        size_t new_size = a->size * 2;
        unsigned char* reallocated = new_size > INT32_MAX ? NULL : (unsigned char*)realloc(a->array, new_size * sizeof(unsigned char));
        if (reallocated == NULL) {
            free(a->array);
            a->array = NULL;
            return;
        }
        a->array = reallocated;
        a->size = new_size;
    }
    a->array[a->used++] = element;
}

static void freeUnsignedCharArray(UnsignedCharArray* a) {
    free(a->array);
    a->array = NULL;
    a->used = a->size = 0;
}

#endif // !_CHAR_ARRAY_H_
