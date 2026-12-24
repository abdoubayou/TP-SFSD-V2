#include <time.h>
#include "queries.h"

static SubscriberFile subs;
static ComFile coms;
static ConFile cons;
static File stations;

static int openAll(char mode)
{
    if (!openSubscribers(&subs, "subscribers.bin", "names.idx", mode))
        return 0;
    if (!openCommunications(&coms, "communications.bin", "communications.idx", mode))
        return 0;
    if (!openConnections(&cons, "connections.bin", "connections.idx", mode))
        return 0;
    if (!openFile(&stations, "stations.bin", mode))
        return 0;
    return 1;
}

static void closeAll(void)
{
    closeSubscribers(&subs);
    closeCommunications(&coms);
    closeConnections(&cons);
    closeFile(&stations);
}

static void readText(char *message, char *text, int size)
{
    char line[200];
    int c;

    printf("%s: ", message);
    if (fgets(line, sizeof(line), stdin) == NULL) {
        closeAll();
        exit(0);
    }
    if (strchr(line, '\n') == NULL) {
        c = getchar();
        while (c != '\n' && c != EOF)
            c = getchar();
    }
    line[strcspn(line, "\r\n")] = '\0';
    strncpy(text, line, size - 1);
    text[size - 1] = '\0';
}

static int readInt(char *message)
{
    char line[20];

    readText(message, line, sizeof(line));
    return atoi(line);
}

static int stationExists(int stID, Station *s)
{
    Block buf;
    Station *t = (Station *)buf.data;
    int i, j;

    if (!searchStation(&stations, stID, &i, &j))
        return 0;
    ReadBlock(&stations, i, &buf);
    *s = t[j];
    return 1;
}

static void randomDate(char *date, int month)
{
    sprintf(date, "%02d-%02d-2026 %02d:%02d:%02d", 1 + rand() % 28, month,
            rand() % 24, rand() % 50, rand() % 60);
}

static void connectDevice(char *phone, Station s, char *date)
{
    Connection c;

    memset(&c, 0, sizeof(Connection));
    strcpy(c.timestamp, date);
    strcpy(c.phoneNum, phone);
    c.x = s.x + rand() % 141 - 70;
    c.y = s.y + rand() % 141 - 70;
    c.stID = s.stID;
    insertConnection(&cons, c);
}

static int loadPhones(char phones[][PHONE_SIZE], int max)
{
    Block buf;
    int b, i, pos, count = 0;

    b = getHeader(&subs.data, H_HEAD);
    while (b != -1) {
        ReadBlock(&subs.data, b, &buf);
        pos = 0;
        for (i = 0; i < buf.nb && count < max; i++) {
            strncpy(phones[count], buf.data + pos, PHONE_SIZE - 1);
            phones[count][PHONE_SIZE - 1] = '\0';
            count++;
            pos += strlen(buf.data + pos) + 1;
        }
        b = buf.next;
    }
    return count;
}

static void generateData(int nbSubs, int nbStations, int nbComs)
{
    static char phones[MAX_INDEX][PHONE_SIZE];
    Station first, second, s;
    Communication c;
    char date[40];
    int i, k, n, next = 0, needed, st;

    closeAll();
    if (!openAll('n')) {
        printf("Cannot create the files\n");
        exit(1);
    }

    generateSubscribers(&subs, nbSubs);
    generateStations(&stations, nbStations);
    n = loadPhones(phones, MAX_INDEX);

    stationExists(1, &first);
    stationExists(2, &second);
    second.x = first.x + 100;
    second.y = first.y;
    updateStation(&stations, second);

    for (i = 0; i < nbComs; i++) {
        memset(&c, 0, sizeof(Communication));
        strcpy(c.phoneNum, phones[rand() % n]);
        randomDate(c.start, 10 + rand() % 2);
        strcpy(c.end, c.start);
        k = atoi(c.start + 14) + 1 + rand() % 9;
        c.end[14] = '0' + k / 10;
        c.end[15] = '0' + k % 10;
        c.status = 'T';
        if (rand() % 5 == 0)
            c.status = 'D';
        addCommunication(&coms, c);
    }

    for (i = 0; i < n; i++) {
        stationExists(1 + rand() % nbStations, &s);
        randomDate(date, 10);
        connectDevice(phones[i], s, date);
    }

    for (st = 1; st <= 3; st += 2) {
        stationExists(st, &s);
        needed = (s.maxCapacity * 9 + 9) / 10;
        for (i = 0; i < needed && next < n; i++) {
            sprintf(date, "24-12-2026 08:%02d:%02d", rand() % 60, rand() % 60);
            connectDevice(phones[next], s, date);
            startCommunication(&coms, phones[next], date);
            next++;
        }
    }

    for (i = 0; i < 10 && next < n && nbStations > 3; i++) {
        stationExists(4 + rand() % (nbStations - 3), &s);
        sprintf(date, "24-12-2026 09:%02d:%02d", rand() % 60, rand() % 60);
        connectDevice(phones[next], s, date);
        startCommunication(&coms, phones[next], date);
        next++;
    }

    printf("Data generated (stations 1 and 3 are congested)\n");
}

static void initialize(void)
{
    int nbSubs, nbStations, nbComs;

    printf("This will erase the current data\n");
    nbSubs = readInt("Number of subscribers (100 to 1000)");
    nbStations = readInt("Number of stations (3 to 50)");
    nbComs = readInt("Number of old communications (0 to 5000)");

    if (nbSubs < 100 || nbSubs > 1000 || nbStations < 3 || nbStations > 50
            || nbComs < 0 || nbComs > 5000) {
        printf("Wrong values\n");
        return;
    }

    resetCost();
    generateData(nbSubs, nbStations, nbComs);
}

static void readSubscriber(Subscriber *s)
{
    memset(s, 0, sizeof(Subscriber));
    readText("Phone number (10 digits)", s->phoneNum, PHONE_SIZE);
    s->balance = readInt("Balance");
    readText("Name", s->name, NAME_SIZE);
    readText("Address", s->address, ADDRESS_SIZE);
}

static void subscriberMenu(int choice)
{
    Subscriber s;
    char phone[PHONE_SIZE];
    int ok;

    if (choice == 1 || choice == 3) {
        readSubscriber(&s);
        resetCost();
        if (choice == 1)
            ok = insertSubscriber(&subs, s);
        else
            ok = updateSubscriber(&subs, s);
    } else {
        readText("Phone number", phone, PHONE_SIZE);
        resetCost();
        ok = deleteSubscriber(&subs, phone);
    }

    if (ok)
        printf("Done\n");
    else
        printf("Operation failed\n");
}

static void startMenu(void)
{
    Subscriber s;
    char phone[PHONE_SIZE], date[DATE_SIZE];
    int id;

    readText("Phone number", phone, PHONE_SIZE);
    readText("Start (dd-mm-yyyy hh:mm:ss)", date, DATE_SIZE);
    resetCost();

    if (!searchSubscriber(&subs, phone, &s)) {
        printf("Subscriber not found\n");
        return;
    }

    id = startCommunication(&coms, phone, date);
    if (id)
        printf("Communication #%d started\n", id);
    else
        printf("Wrong date\n");
}

static void endMenu(void)
{
    char phone[PHONE_SIZE], date[DATE_SIZE], status[5];
    int id;

    readText("Phone number", phone, PHONE_SIZE);
    id = readInt("Communication ID");
    readText("End (dd-mm-yyyy hh:mm:ss)", date, DATE_SIZE);
    readText("Status (T or D)", status, sizeof(status));
    resetCost();

    if (endCommunication(&coms, phone, id, date, status[0]))
        printf("Done\n");
    else
        printf("Operation failed\n");
}

static void stationMenu(int choice)
{
    Station s;
    int ok;

    s.stID = readInt("Station ID");

    if (choice != 7) {
        s.x = readInt("x");
        s.y = readInt("y");
        s.radius = readInt("Coverage radius");
        s.maxCapacity = readInt("Max capacity");
        if (s.stID <= 0 || s.radius <= 0 || s.maxCapacity <= 0) {
            printf("Wrong values\n");
            return;
        }
    }

    resetCost();
    if (choice == 6)
        ok = insertStation(&stations, s);
    else if (choice == 7)
        ok = deleteStation(&stations, s.stID);
    else
        ok = updateStation(&stations, s);

    if (ok)
        printf("Done\n");
    else
        printf("Operation failed\n");
}

static void connectionMenu(void)
{
    Connection c;
    Subscriber sub;
    Station s;
    long long dx, dy, r;

    memset(&c, 0, sizeof(Connection));
    readText("Phone number", c.phoneNum, PHONE_SIZE);
    c.stID = readInt("Station ID");
    c.x = readInt("x");
    c.y = readInt("y");
    readText("Time (dd-mm-yyyy hh:mm:ss)", c.timestamp, DATE_SIZE);
    resetCost();

    if (!searchSubscriber(&subs, c.phoneNum, &sub)) {
        printf("Subscriber not found\n");
        return;
    }
    if (!stationExists(c.stID, &s)) {
        printf("Station not found\n");
        return;
    }

    dx = c.x - s.x;
    dy = c.y - s.y;
    r = s.radius;
    if (dx * dx + dy * dy > r * r) {
        printf("This position is not covered by the station\n");
        return;
    }

    if (insertConnection(&cons, c))
        printf("Done\n");
    else
        printf("Wrong date\n");
}

static void purgeMenu(int choice)
{
    static Communication ongoing[MAX_ONGOING];
    char date[DATE_SIZE];
    int n, removed;

    readText("Delete records older than (dd-mm-yyyy hh:mm:ss)", date, DATE_SIZE);
    resetCost();

    if (choice == 11) {
        removed = purgeCommunications(&coms, date);
    } else {
        n = getOngoing(&coms, ongoing, MAX_ONGOING);
        removed = purgeConnections(&cons, date, ongoing, n);
    }

    if (removed < 0)
        printf("Wrong date\n");
    else
        printf("%d records deleted\n", removed);
}

static void queryMenu(int choice)
{
    char name[NAME_SIZE], phone[PHONE_SIZE], t1[DATE_SIZE], t2[DATE_SIZE];
    int stID, n;

    if (choice == 14) {
        readText("Subscriber name", name, NAME_SIZE);
        resetCost();
        queryHistory(&subs, &coms, name);
    } else if (choice == 15) {
        resetCost();
        queryCongested(&stations, &coms, &cons);
    } else if (choice == 16) {
        readText("From (dd-mm-yyyy hh:mm:ss)", t1, DATE_SIZE);
        readText("To (dd-mm-yyyy hh:mm:ss)", t2, DATE_SIZE);
        resetCost();
        queryFailed(&coms, t1, t2);
    } else if (choice == 17) {
        stID = readInt("Station ID");
        n = readInt("Number of devices");
        resetCost();
        queryFarthest(&stations, &coms, &cons, stID, n);
    } else {
        readText("Phone number", phone, PHONE_SIZE);
        resetCost();
        queryHandover(&stations, &coms, &cons, phone);
    }
}

static void showMenu(void)
{
    printf("\n===== MobilESI =====\n");
    printf(" 1. Insert subscriber        2. Delete subscriber\n");
    printf(" 3. Update subscriber        4. Start communication\n");
    printf(" 5. End communication        6. Insert station\n");
    printf(" 7. Delete station           8. Update station\n");
    printf(" 9. Insert connection       10. Generate data\n");
    printf("11. Purge communications    12. Purge connections\n");
    printf("13. Display files and indexes\n");
    printf("14. Q1: history by name\n");
    printf("15. Q2: congested stations\n");
    printf("16. Q3: failed communications\n");
    printf("17. Q4: farthest devices\n");
    printf("18. Q5: handover candidates\n");
    printf(" 0. Quit\n");
}

static void displayMenu(void)
{
    int file, what;

    file = readInt("1.Subscribers 2.Communications 3.Stations 4.Connections");
    what = readInt("1.Content 2.Information");
    resetCost();

    if (file == 1 && what == 1)
        displaySubscribers(&subs);
    else if (file == 1 && what == 2)
        displaySubscribersInfo(&subs);
    else if (file == 2 && what == 1)
        displayCommunications(&coms);
    else if (file == 2 && what == 2)
        displayCommunicationsInfo(&coms);
    else if (file == 3 && what == 1)
        displayStations(&stations);
    else if (file == 3 && what == 2)
        displayStationsInfo(&stations);
    else if (file == 4 && what == 1)
        displayConnections(&cons);
    else if (file == 4 && what == 2)
        displayConnectionsInfo(&cons);
    else
        printf("Wrong choice\n");
}

int main(void)
{
    FILE *f;
    char mode = 'n';
    char line[20];
    int choice;

    srand(time(NULL));

    f = fopen("stations.bin", "rb");
    if (f != NULL) {
        mode = 'r';
        fclose(f);
    }

    if (!openAll(mode)) {
        printf("Cannot open the files\n");
        return 1;
    }

    while (1) {
        showMenu();
        readText("Choice", line, sizeof(line));
        choice = atoi(line);
        resetCost();

        if (strcmp(line, "0") == 0)
            break;
        else if (choice >= 1 && choice <= 3)
            subscriberMenu(choice);
        else if (choice == 4)
            startMenu();
        else if (choice == 5)
            endMenu();
        else if (choice >= 6 && choice <= 8)
            stationMenu(choice);
        else if (choice == 9)
            connectionMenu();
        else if (choice == 10)
            initialize();
        else if (choice == 11 || choice == 12)
            purgeMenu(choice);
        else if (choice == 13)
            displayMenu();
        else if (choice >= 14 && choice <= 18)
            queryMenu(choice);
        else {
            printf("Wrong choice\n");
            continue;
        }

        printCost();
    }

    closeAll();
    return 0;
}
