#ifndef MACHINE_ABSTRAITE_H
#define MACHINE_ABSTRAITE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DATA_SIZE 512

#define H_NBBLOCKS 0
#define H_NBRECORDS 1
#define H_HEAD 2
#define H_TAIL 3
#define H_FREE 4
#define H_NBDELETED 5
#define H_ROOT 6
#define H_LASTID 7
#define HEADER_SIZE 8

typedef struct {
    int nb;
    int used;
    int next;
    char data[DATA_SIZE];
} Block;

typedef struct {
    FILE *f;
    int header[HEADER_SIZE];
} File;

extern int nbReads;
extern int nbWrites;

int openFile(File *file, char *name, char mode);
void closeFile(File *file);
void ReadBlock(File *file, int i, Block *buf);
void WriteBlock(File *file, int i, Block *buf);
int getHeader(File *file, int field);
void SetHeader(File *file, int field, int value);
int AllocBlock(File *file);
void FreeBlock(File *file, int i);
void resetCost(void);
void printCost(void);

#endif
