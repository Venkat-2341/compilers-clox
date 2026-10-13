#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "serialize.h"
#include "globals.h"
#include "object.h"
#include "vm.h"
#define HEADING "LOXC"
#define VERSION 1
#define TAG_NUM 0
#define TAG_STR 1

static void write32(FILE* f, uint32_t v) {
  fwrite(&v, sizeof v, 1, f);
}

bool writeCompiled(ObjFunction* function, const char* path) {
  FILE* f = fopen(path, "wb");
  if (f == NULL) {
    fprintf(stderr, "Could not open \"%s\" for writing.\n", path);
    return false;
  }
  Chunk* chunk = &function->chunk;

  // headings
  fwrite(HEADING, 1, 4, f);
  fputc(VERSION, f);

  //  globals
  write32(f, vm.globals.globalsCount);
  for (int i = 0; i < vm.globals.globalsCount; i++) {
    ObjString* name = vm.globals.globalsName[i];
    write32(f, name->length);
    fwrite(name->chars, 1, name->length, f);
  }

  // Bytecode and line nos
  write32(f, chunk->count);
  fwrite(chunk->code, 1, chunk->count, f);
  for (int i = 0; i < chunk->count; i++) {
    write32(f, chunk->lines[i]);
  }

  //Constants
  write32(f, chunk->constants.count);
  for (int i = 0; i < chunk->constants.count; i++) {
    Value v = chunk->constants.values[i];
    if (IS_NUMBER(v)) {
      fputc(TAG_NUM, f);
      double d = AS_NUMBER(v);
      fwrite(&d, sizeof d, 1, f);
    } 
    else if (IS_STRING(v)) {
      fputc(TAG_STR, f);
      write32(f, AS_STRING(v)->length);
      fwrite(AS_CSTRING(v), 1, AS_STRING(v)->length, f);
    } 
    else {
      fprintf(stderr, "This  type of constant can't be serialized\n");
      fclose(f);
      remove(path);         
      return false;
    }
  }
  fclose(f);
  return true;
}

static bool read32(FILE* f, uint32_t* out) {
  return fread(out, sizeof *out, 1, f) == 1;
}

static char* readChars(FILE* f, uint32_t len) {
  char* buf = (char*)malloc(len + 1);
  if (buf == NULL) return NULL;
  if (fread(buf, 1, len, f) != len) {
     free(buf); 
     return NULL; 
  }
  buf[len] = '\0';
  return buf;
}
ObjFunction* readCompiled(const char* path) {
  FILE* f = fopen(path, "rb");
  if (f == NULL) {
    fprintf(stderr, "Could not open \"%s\".\n", path);
    return NULL;
  }

  // Header
  char vec[4];
  if (fread(vec, 1, 4, f) != 4 || memcmp(vec, HEADING, 4) != 0 ||
      fgetc(f) != VERSION) {
    fprintf(stderr, "\"%s\" is not a valid compiled Lox  file\n", path);
    fclose(f);
    return NULL;
  }
  ObjFunction* function = newFunction();
  push(OBJ_VAL(function));
  Chunk* chunk = &function->chunk;
  uint8_t* code = NULL;     
  char* text = NULL;
  uint32_t n, len;

  // Globals 
  if (!read32(f, &n) || n > UINT8_COUNT) goto fail;
  for (uint32_t i = 0; i < n; i++) {
    if (!read32(f, &len)) goto fail;
    text = readChars(f, len);
    if (text == NULL) goto fail;

    ObjString* name = copyString(text, len);
    free(text);
    text = NULL;

    push(OBJ_VAL(name));                       
    uint8_t slot = allocateGlobalSlot(name, &vm.globals);
    pop();
    if (slot != i) goto fail;                  
  }

  // Code and line nos
  if (!read32(f, &n)) goto fail;
  code = (uint8_t*)malloc(n ? n : 1);
  if (code == NULL || fread(code, 1, n, f) != n) goto fail;
  for (uint32_t i = 0; i < n; i++) {
    uint32_t line;
    if (!read32(f, &line)) goto fail;
    writeChunk(chunk, code[i], (int)line);
  }
  free(code);
  code = NULL;

  // Constants
  if (!read32(f, &n)) goto fail;
  for (uint32_t i = 0; i < n; i++) {
    int tag = fgetc(f);
    if (tag == TAG_NUM) {
      double d;
      if (fread(&d, sizeof d, 1, f) != 1) goto fail;
      addConstant(chunk, NUMBER_VAL(d));
    } 
    else if (tag == TAG_STR) {
      if (!read32(f, &len)) goto fail;
      text = readChars(f, len);
      if (text == NULL) goto fail;
      ObjString* s = copyString(text, len);
      free(text);
      text = NULL;
      addConstant(chunk, OBJ_VAL(s));
    } 
    else {
      goto fail;                               
    }
  }
  pop();
  fclose(f);
  return function;

fail:
  fprintf(stderr, "Compiled file is corrupted \"%s\".\n", path);
  free(code);
  free(text);
  pop();
  fclose(f);
  return NULL;
}