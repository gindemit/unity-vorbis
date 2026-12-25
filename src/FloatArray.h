#ifndef _FLOAT_ARRAY_H_
#define _FLOAT_ARRAY_H_

typedef struct {
    float* array;
    size_t used;
    size_t size;
} FloatArray;

static void initFloatArray(FloatArray* a, size_t initialSize) {
    a->array = (float*)malloc(initialSize * sizeof(float));
    a->used = 0;
    a->size = initialSize;
}

/* If the memory runs out, the array is freed and set to NULL, and later inserts do nothing. */
static void insertFloatArray(FloatArray* a, float element) {
    if (a->array == NULL) {
        return;
    }
    // a->used is the number of used entries, because a->array[a->used++] updates a->used only *after* the array has been accessed.
    // Therefore a->used can go up to a->size 
    if (a->used == a->size) {
        // The length is returned to C# as int32_t
        size_t new_size = a->size * 2;
        float* reallocated = new_size > INT32_MAX ? NULL : (float*)realloc(a->array, new_size * sizeof(float));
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

static void freeFloatArray(FloatArray* a) {
    free(a->array);
    a->array = NULL;
    a->used = a->size = 0;
}

#endif // !_FLOAT_ARRAY_H_
