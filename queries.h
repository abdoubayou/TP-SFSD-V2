#ifndef REQUETES_H
#define REQUETES_H

#include "subscribers.h"
#include "communications.h"
#include "connections.h"
#include "stations.h"

#define MAX_ONGOING 2000

void queryHistory(SubscriberFile *sf, ComFile *cf, char *name);
void queryCongested(File *stations, ComFile *cf, ConFile *con);
void queryFailed(ComFile *cf, char *t1, char *t2);
void queryFarthest(File *stations, ComFile *cf, ConFile *con, int stID, int n);
void queryHandover(File *stations, ComFile *cf, ConFile *con, char *phone);

#endif
