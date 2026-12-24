#include "queries.h"

typedef struct {
    char phoneNum[PHONE_SIZE];
    int x;
    int y;
    int stID;
    long long dist;
} Device;

static Communication ongoing[MAX_ONGOING];
static Device devices[MAX_ONGOING];
static int nbOngoing;
static int nbDevices;

static void loadActiveDevices(ComFile *cf, ConFile *con)
{
    Connection c;
    int i, j, found;

    nbOngoing = getOngoing(cf, ongoing, MAX_ONGOING);
    nbDevices = 0;

    for (i = 0; i < nbOngoing; i++) {
        found = 0;
        for (j = 0; j < i; j++)
            if (strcmp(ongoing[i].phoneNum, ongoing[j].phoneNum) == 0)
                found = 1;

        if (!found && lastConnection(con, ongoing[i].phoneNum, &c)) {
            strcpy(devices[nbDevices].phoneNum, c.phoneNum);
            devices[nbDevices].x = c.x;
            devices[nbDevices].y = c.y;
            devices[nbDevices].stID = c.stID;
            nbDevices++;
        }
    }
}

static int countDevices(int stID)
{
    int i, count = 0;

    for (i = 0; i < nbDevices; i++)
        if (devices[i].stID == stID)
            count++;
    return count;
}

static int isCongested(int count, int capacity)
{
    return count * 10 >= capacity * 9;
}

static long long distance(Station s, int x, int y)
{
    long long dx, dy;

    dx = x - s.x;
    dy = y - s.y;
    return dx * dx + dy * dy;
}

static int getStation(File *stations, int stID, Station *s)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int i, j;

    if (!searchStation(stations, stID, &i, &j))
        return 0;
    ReadBlock(stations, i, &buf);
    *s = t[j];
    return 1;
}

void queryHistory(SubscriberFile *sf, ComFile *cf, char *name)
{
    char phones[100][PHONE_SIZE];
    Communication list[500];
    int i, j, n, m;

    n = findByName(sf, name, phones, 100);
    if (n == 0) {
        printf("No subscriber with this name\n");
        return;
    }

    for (i = 0; i < n; i++) {
        m = getHistory(cf, phones[i], list, 500);
        printf("%s (%s): %d communications\n", name, phones[i], m);
        for (j = 0; j < m; j++)
            printCommunication(list[j]);
    }
}

void queryCongested(File *stations, ComFile *cf, ConFile *con)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int i, j, k, d, nb, count, total = 0;

    loadActiveDevices(cf, con);
    nb = getHeader(stations, H_NBBLOCKS);

    for (i = 0; i < nb; i++) {
        ReadBlock(stations, i, &buf);
        for (j = 0; j < buf.nb; j++) {
            count = countDevices(t[j].stID);
            if (!isCongested(count, t[j].maxCapacity))
                continue;

            total++;
            printf("Station %d: %d active devices / capacity %d\n",
                   t[j].stID, count, t[j].maxCapacity);
            for (d = 0; d < nbDevices; d++) {
                if (devices[d].stID != t[j].stID)
                    continue;
                for (k = 0; k < nbOngoing; k++)
                    if (strcmp(ongoing[k].phoneNum, devices[d].phoneNum) == 0)
                        printCommunication(ongoing[k]);
            }
        }
    }

    if (total == 0)
        printf("No congested station\n");
}

void queryFailed(ComFile *cf, char *t1, char *t2)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    long long a, b, v;
    int i, j, nb, count = 0;

    a = dateValue(t1);
    b = dateValue(t2);
    if (a < 0 || b < 0 || a > b) {
        printf("Wrong period\n");
        return;
    }

    nb = getHeader(&cf->data, H_NBBLOCKS);
    for (i = 0; i < nb; i++) {
        ReadBlock(&cf->data, i, &buf);
        for (j = 0; j < buf.nb; j++) {
            if (t[j].status != 'D')
                continue;
            v = dateValue(t[j].end);
            if (v >= a && v <= b) {
                printCommunication(t[j]);
                count++;
            }
        }
    }
    printf("%d failed communications\n", count);
}

void queryFarthest(File *stations, ComFile *cf, ConFile *con, int stID, int n)
{
    Station s;
    Device tmp;
    int i, j, count = 0;

    if (!getStation(stations, stID, &s)) {
        printf("Station not found\n");
        return;
    }

    loadActiveDevices(cf, con);

    for (i = 0; i < nbDevices; i++) {
        if (devices[i].stID == stID) {
            devices[count] = devices[i];
            devices[count].dist = distance(s, devices[i].x, devices[i].y);
            count++;
        }
    }

    for (i = 0; i < count - 1; i++) {
        for (j = i + 1; j < count; j++) {
            if (devices[j].dist > devices[i].dist) {
                tmp = devices[i];
                devices[i] = devices[j];
                devices[j] = tmp;
            }
        }
    }

    if (count == 0)
        printf("No active device on this station\n");

    for (i = 0; i < count && i < n; i++)
        printf("  %s  position: (%d, %d)  distance^2: %lld\n",
               devices[i].phoneNum, devices[i].x, devices[i].y, devices[i].dist);
}

void queryHandover(File *stations, ComFile *cf, ConFile *con, char *phone)
{
    Block buf;
    Station *t = (Station *)buf.data;
    Station s;
    int i, j, nb, count, index = -1, total = 0;
    long long r;

    loadActiveDevices(cf, con);

    for (i = 0; i < nbDevices; i++)
        if (strcmp(devices[i].phoneNum, phone) == 0)
            index = i;

    if (index == -1) {
        printf("This device has no ongoing communication or no connection\n");
        return;
    }

    if (!getStation(stations, devices[index].stID, &s)) {
        printf("The station of this device does not exist\n");
        return;
    }

    count = countDevices(s.stID);
    printf("Device is on station %d (%d / %d)\n", s.stID, count, s.maxCapacity);
    if (!isCongested(count, s.maxCapacity)) {
        printf("This station is not overloaded\n");
        return;
    }

    nb = getHeader(stations, H_NBBLOCKS);
    for (i = 0; i < nb; i++) {
        ReadBlock(stations, i, &buf);
        for (j = 0; j < buf.nb; j++) {
            if (t[j].stID == s.stID)
                continue;
            r = t[j].radius;
            count = countDevices(t[j].stID);
            if (distance(t[j], devices[index].x, devices[index].y) <= r * r
                    && !isCongested(count + 1, t[j].maxCapacity)) {
                printf("  Station %d can take it (%d / %d)\n",
                       t[j].stID, count, t[j].maxCapacity);
                total++;
            }
        }
    }

    if (total == 0)
        printf("No station can take this device\n");
}
