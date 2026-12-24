#ifndef CONNEXIONS_H
#define CONNEXIONS_H

#include "abstract_machine.h"
#include "communications.h"

#define MAX_CON_BLOCK ((int)(DATA_SIZE / sizeof(Connection)))

typedef struct {
    char timestamp[DATE_SIZE];
    char phoneNum[PHONE_SIZE];
    int x;
    int y;
    int stID;
} Connection;

typedef struct {
    File data;
    File tree;
} ConFile;

int openConnections(ConFile *cf, char *dataName, char *treeName, char mode);
void closeConnections(ConFile *cf);
int insertConnection(ConFile *cf, Connection c);
int lastConnection(ConFile *cf, char *phone, Connection *c);
int purgeConnections(ConFile *cf, char *limit, Communication ongoing[], int nbOngoing);
void displayConnections(ConFile *cf);
void displayConnectionsInfo(ConFile *cf);

#endif
