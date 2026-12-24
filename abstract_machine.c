#include "abstract_machine.h"

int nbReads = 0;
int nbWrites = 0;

static void writeHeader(File *file)
{
    fseek(file->f, 0, SEEK_SET);
    fwrite(file->header, sizeof(int), HEADER_SIZE, file->f);
}

int openFile(File *file, char *name, char mode)
{
    int i;
    if (mode == 'n')
    {
        file->f = fopen(name, "wb+");
        if (file->f == NULL)
            return 0;
        for (i = 0; i < HEADER_SIZE; i++)
            file->header[i] = 0;
        file->header[H_HEAD] = -1;
        file->header[H_TAIL] = -1;
        file->header[H_FREE] = -1;
        file->header[H_ROOT] = -1;
        writeHeader(file);
    }
    else
    {
        file->f = fopen(name, "rb+");
        if (file->f == NULL)
            return 0;
        if (fread(file->header, sizeof(int), HEADER_SIZE, file->f) != HEADER_SIZE)
        {
            fclose(file->f);
            return 0;
        }
    }
    return 1;
}

void closeFile(File *file)
{
    writeHeader(file);
    fclose(file->f);
}

void ReadBlock(File *file, int i, Block *buf)
{
    memset(buf, 0, sizeof(Block));
    fseek(file->f, HEADER_SIZE * sizeof(int) + i * sizeof(Block), SEEK_SET);
    if (fread(buf, sizeof(Block), 1, file->f) != 1)
        printf("Error reading block %d\n", i);
    nbReads++;
}

void WriteBlock(File *file, int i, Block *buf)
{
    fseek(file->f, HEADER_SIZE * sizeof(int) + i * sizeof(Block), SEEK_SET);
    if (fwrite(buf, sizeof(Block), 1, file->f) != 1)
        printf("Error writing block %d\n", i);
    nbWrites++;
}

int getHeader(File *file, int field)
{
    return file->header[field];
}

void SetHeader(File *file, int field, int value)
{
    file->header[field] = value;
}

int AllocBlock(File *file)
{
    Block buf;
    int i;

    i = getHeader(file, H_FREE);
    if (i != -1)
    {
        ReadBlock(file, i, &buf);
        SetHeader(file, H_FREE, buf.next);
    }
    else
    {
        i = getHeader(file, H_NBBLOCKS);
        SetHeader(file, H_NBBLOCKS, i + 1);
    }
    return i;
}

void FreeBlock(File *file, int i)
{
    Block buf;

    memset(&buf, 0, sizeof(Block));
    buf.next = getHeader(file, H_FREE);
    WriteBlock(file, i, &buf);
    SetHeader(file, H_FREE, i);
}

void resetCost(void)
{
    nbReads = 0;
    nbWrites = 0;
}

void printCost(void)
{
    printf("Cost: %d reads, %d writes\n", nbReads, nbWrites);
}
