#ifndef COMMUNICATIONS_H
#define COMMUNICATIONS_H

#include "abstract_machine.h"
#include "subscribers.h"

#define DATE_SIZE 20
#define MAX_ENTRIES 10
#define MAX_COM_BLOCK ((int)(DATA_SIZE / sizeof(Communication)))

typedef struct {
    int comID;
    char phoneNum[PHONE_SIZE];
    char start[DATE_SIZE];
    char end[DATE_SIZE];
    char status;
} Communication;

typedef struct {
    char phoneNum[PHONE_SIZE];
    int block;
    int pos;
} Entry;

typedef struct {
    int leaf;
    int n;
    int child[MAX_ENTRIES + 1];
    Entry e[MAX_ENTRIES];
} TreeNode;

typedef struct {
    File data;
    File tree;
} ComFile;

long long dateValue(char *date);
int compareEntry(Entry a, Entry b);
void resetTree(File *file);
int treeHeight(File *file);

int openCommunications(ComFile *cf, char *dataName, char *treeName, char mode);
void closeCommunications(ComFile *cf);
int startCommunication(ComFile *cf, char *phone, char *start);
int addCommunication(ComFile *cf, Communication c);
int endCommunication(ComFile *cf, char *phone, int comID, char *end, char status);
int purgeCommunications(ComFile *cf, char *limit);
int getHistory(ComFile *cf, char *phone, Communication list[], int max);
int getOngoing(ComFile *cf, Communication list[], int max);
void printCommunication(Communication c);
void displayCommunications(ComFile *cf);
void displayCommunicationsInfo(ComFile *cf);

#endif
