#ifndef STATIONS_H
#define STATIONS_H

#include "abstract_machine.h"

#define MAX_STATIONS_BLOCK ((int)(DATA_SIZE / sizeof(Station)))

typedef struct {
    int stID;
    int x;
    int y;
    int radius;
    int maxCapacity;
} Station;

int searchStation(File *file, int stID, int *i, int *j);
int insertStation(File *file, Station s);
int deleteStation(File *file, int stID);
int updateStation(File *file, Station s);
void generateStations(File *file, int n);
void displayStations(File *file);
void displayStationsInfo(File *file);

#endif
