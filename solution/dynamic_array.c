#include "dynamic_array.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// Create a new DynamicArray with given initial capacity
DynamicArray *da_create(size_t init_capacity)
{
    DynamicArray *da = malloc(sizeof(DynamicArray));
    if (da == NULL)
    {
        exit(-1);
    }

    (*da).data = malloc(init_capacity * sizeof(char *));
    if ((*da).data == NULL)
    {
        exit(-1);
    }

    (*da).size = 0;
    (*da).capacity = init_capacity;

    return da;
}

// Add element to Dynamic Array at the end. Handles resizing if necessary
void da_put(DynamicArray *da, const char *val)
{
    if ((*da).size < (*da).capacity)
    {
        (*da).data[(*da).size] = strdup(val);
    }
    else if ((*da).size == (*da).capacity)
    {
        (*da).data = realloc((*da).data, (*da).capacity * 2 * sizeof(char *)); //(*da).capacity+1) * sizeof(char*) fonctionne mais c'est lent
        if ((*da).data == NULL)
        {
            exit(-1);
        }
        (*da).data[(*da).size] = strdup(val);
        (*da).capacity *= 2;
    }
    (*da).size++;
}

// Get element at an index (NULL if not found)
char *da_get(DynamicArray *da, const size_t ind)
{
    if (ind >= (*da).size)
    {
        return NULL;
    }
    else
    {
        return (*da).data[ind];
    }
}

// Delete Element at an index (handles packing)
void da_delete(DynamicArray *da, const size_t ind)
{
    if (ind >= (*da).size)
    {
        return;
    }
    else
    {
        free((*da).data[ind]);
        for (size_t i = ind; i < (*da).size; i++)
        {
            (*da).data[i] = (*da).data[i + 1];
        }
        (*da).size -= 1;
    }
}

// Print Elements line after line
void da_print(DynamicArray *da)
{
    for (size_t i = 0; i < (*da).size; i++)
    {
        printf("%s\n", (*da).data[i]);
    }
}

// Free whole DynamicArray
void da_free(DynamicArray *da)
{
    for (size_t i = 0; i < (*da).size; i++)
    {
        free((*da).data[i]);
    }
    free((*da).data);
    free(da);
}