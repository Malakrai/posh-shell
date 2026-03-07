#include "dynamic_array.h"

#include <stdlib.h>

// Create a new DynamicArray with given initial capacity
DynamicArray* da_create(size_t init_capacity){
    DynamicArray *da = malloc(sizeof(DynamicArray));    
    if (da==NULL) {exit(-1);}

    (*da).data = malloc(init_capacity * sizeof(char*));
    if ((*da).data == NULL) {exit(-1);}

    (*da).size = 0;
    (*da).capacity = init_capacity;

    return da;
}


// Add element to Dynamic Array at the end. Handles resizing if necessary
void da_put(DynamicArray *da, const char* val){
    
}