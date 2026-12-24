#ifndef ABONNES_H
#define ABONNES_H

#include "abstract_machine.h"

#define PHONE_SIZE 11
#define NAME_SIZE 41
#define ADDRESS_SIZE 81
#define KEY_SIZE (NAME_SIZE + PHONE_SIZE)
#define MAX_KEYS 8
#define MAX_INDEX 1000
#define MAX_SUB_BLOCK 40

typedef struct {
    char phoneNum[PHONE_SIZE];
    int balance;
    char name[NAME_SIZE];
    char address[ADDRESS_SIZE];
} Subscriber;

typedef struct {
    char key[PHONE_SIZE];
    int block;
} IndexEntry;

typedef struct {
    int leaf;
    int n;
    int child[MAX_KEYS + 1];
    char key[MAX_KEYS][KEY_SIZE];
} NameNode;

typedef struct {
    File data;
    File names;
    IndexEntry tab[MAX_INDEX];
    int tabSize;
} SubscriberFile;

int openSubscribers(SubscriberFile *sf, char *dataName, char *treeName, char mode);
void closeSubscribers(SubscriberFile *sf);
int searchSubscriber(SubscriberFile *sf, char *phone, Subscriber *s);
int insertSubscriber(SubscriberFile *sf, Subscriber s);
int deleteSubscriber(SubscriberFile *sf, char *phone);
int updateSubscriber(SubscriberFile *sf, Subscriber s);
int findByName(SubscriberFile *sf, char *name, char phones[][PHONE_SIZE], int max);
void generateSubscribers(SubscriberFile *sf, int n);
void displaySubscribers(SubscriberFile *sf);
void displaySubscribersInfo(SubscriberFile *sf);

#endif
