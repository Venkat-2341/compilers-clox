#ifndef clox_serialize_h
#define clox_serialize_h

#include "object.h"

bool writeCompiled(ObjFunction* function, const char* path);
ObjFunction* readCompiled(const char* path);   

#endif