#include "posh.h"
#include "pipeline.h"
#include "dynamic_array.h"

#include <unistd.h>
#include <string.h>
#include <stdio.h>

void execute_pipeline(char *cmdline) {
    DynamicArray *da = da_create(1);
    char *token = strtok(cmdline, "|");
    while (token != NULL) {
        if (is_blank(token)==1) {posh_warn(EMPTY_PIPE_SEGMENT);da_free(da);return;}
        da_put(da, token);
        token = strtok(NULL, "|");
    }
}

int is_blank(char *c){
    while(*c!='\0'){
        if (*c!=' '){return 0;}
        c++;
    }
    return 1;
}