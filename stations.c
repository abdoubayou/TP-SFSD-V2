#include "stations.h"

int searchStation(File *file, int stID, int *i, int *j)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int low, high, mid, inf, sup, m, nb;

    nb = getHeader(file, H_NBBLOCKS);
    low = 0;
    high = nb - 1;

    while (low <= high) {
        mid = (low + high) / 2;
        ReadBlock(file, mid, &buf);

        if (stID < t[0].stID) {
            high = mid - 1;
        } else if (stID > t[buf.nb - 1].stID) {
            low = mid + 1;
        } else {
            *i = mid;
            inf = 0;
            sup = buf.nb - 1;
            while (inf <= sup) {
                m = (inf + sup) / 2;
                if (t[m].stID == stID) {
                    *j = m;
                    return 1;
                }
                if (stID < t[m].stID)
                    sup = m - 1;
                else
                    inf = m + 1;
            }
            *j = inf;
            return 0;
        }
    }

    *i = low;
    *j = 0;
    if (low == nb && nb > 0) {
        ReadBlock(file, nb - 1, &buf);
        if (buf.nb < MAX_STATIONS_BLOCK) {
            *i = nb - 1;
            *j = buf.nb;
        }
    }
    return 0;
}

int insertStation(File *file, Station s)
{
    Block buf;
    Station *t = (Station *)buf.data;
    Station last;
    int i, j, k, nb;
    int done = 0;

    if (searchStation(file, s.stID, &i, &j))
        return 0;

    nb = getHeader(file, H_NBBLOCKS);

    while (!done && i < nb) {
        ReadBlock(file, i, &buf);
        if (buf.nb < MAX_STATIONS_BLOCK) {
            for (k = buf.nb; k > j; k--)
                t[k] = t[k - 1];
            t[j] = s;
            buf.nb++;
            WriteBlock(file, i, &buf);
            done = 1;
        } else {
            last = t[MAX_STATIONS_BLOCK - 1];
            for (k = MAX_STATIONS_BLOCK - 1; k > j; k--)
                t[k] = t[k - 1];
            t[j] = s;
            WriteBlock(file, i, &buf);
            s = last;
            i++;
            j = 0;
        }
    }

    if (!done) {
        i = AllocBlock(file);
        memset(&buf, 0, sizeof(Block));
        t[0] = s;
        buf.nb = 1;
        WriteBlock(file, i, &buf);
    }

    SetHeader(file, H_NBRECORDS, getHeader(file, H_NBRECORDS) + 1);
    return 1;
}

int deleteStation(File *file, int stID)
{
    Block buf, next;
    Station *t = (Station *)buf.data;
    Station *u = (Station *)next.data;
    int i, j, k, nb;

    if (!searchStation(file, stID, &i, &j))
        return 0;

    nb = getHeader(file, H_NBBLOCKS);
    ReadBlock(file, i, &buf);

    for (k = j; k < buf.nb - 1; k++)
        t[k] = t[k + 1];
    buf.nb--;

    while (i < nb - 1) {
        ReadBlock(file, i + 1, &next);
        t[buf.nb] = u[0];
        buf.nb++;
        WriteBlock(file, i, &buf);

        for (k = 0; k < next.nb - 1; k++)
            u[k] = u[k + 1];
        next.nb--;

        buf = next;
        i++;
    }

    if (buf.nb == 0)
        SetHeader(file, H_NBBLOCKS, nb - 1);
    else
        WriteBlock(file, i, &buf);

    SetHeader(file, H_NBRECORDS, getHeader(file, H_NBRECORDS) - 1);
    return 1;
}

int updateStation(File *file, Station s)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int i, j;

    if (!searchStation(file, s.stID, &i, &j))
        return 0;

    ReadBlock(file, i, &buf);
    t[j] = s;
    WriteBlock(file, i, &buf);
    return 1;
}

void generateStations(File *file, int n)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int k, i;

    memset(&buf, 0, sizeof(Block));

    for (k = 1; k <= n; k++) {
        t[buf.nb].stID = k;
        t[buf.nb].x = rand() % 1001;
        t[buf.nb].y = rand() % 1001;
        t[buf.nb].radius = 200 + rand() % 201;
        t[buf.nb].maxCapacity = 5 + rand() % 10;
        buf.nb++;

        if (buf.nb == MAX_STATIONS_BLOCK || k == n) {
            i = AllocBlock(file);
            WriteBlock(file, i, &buf);
            memset(&buf, 0, sizeof(Block));
        }
    }

    SetHeader(file, H_NBRECORDS, n);
}

void displayStations(File *file)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int i, j, nb;

    nb = getHeader(file, H_NBBLOCKS);

    for (i = 0; i < nb; i++) {
        ReadBlock(file, i, &buf);
        printf("Block %d (%d records)\n", i, buf.nb);
        for (j = 0; j < buf.nb; j++)
            printf("  ID: %d  Position: (%d, %d)  Radius: %d  Capacity: %d\n",
                   t[j].stID, t[j].x, t[j].y, t[j].radius, t[j].maxCapacity);
    }
}

void displayStationsInfo(File *file)
{
    int nb, n;

    nb = getHeader(file, H_NBBLOCKS);
    n = getHeader(file, H_NBRECORDS);

    printf("Stations file (TOF)\n");
    printf("Blocks: %d\n", nb);
    printf("Records: %d\n", n);
    printf("Records per block: %d\n", MAX_STATIONS_BLOCK);
    if (nb > 0)
        printf("Load factor: %.1f%%\n", 100.0 * n / (nb * MAX_STATIONS_BLOCK));
}
