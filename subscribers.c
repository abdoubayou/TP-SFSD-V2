#include "subscribers.h"

static int recordSize(Subscriber s)
{
    return snprintf(NULL, 0, "%s;%d;%s;%s", s.phoneNum, s.balance, s.name, s.address) + 1;
}

static int unpackBlock(Block *buf, Subscriber t[])
{
    int i, pos = 0;

    for (i = 0; i < buf->nb; i++) {
        sscanf(buf->data + pos, "%10[^;];%d;%40[^;];%80[^;]",
               t[i].phoneNum, &t[i].balance, t[i].name, t[i].address);
        pos += strlen(buf->data + pos) + 1;
    }
    return buf->nb;
}

static void packBlock(Block *buf, Subscriber t[], int n)
{
    int i, pos = 0;

    memset(buf->data, 0, DATA_SIZE);
    for (i = 0; i < n; i++) {
        sprintf(buf->data + pos, "%s;%d;%s;%s",
                t[i].phoneNum, t[i].balance, t[i].name, t[i].address);
        pos += recordSize(t[i]);
    }
    buf->nb = n;
    buf->used = pos;
}

static int validSubscriber(Subscriber s)
{
    int i;

    if (strlen(s.phoneNum) != PHONE_SIZE - 1)
        return 0;
    for (i = 0; i < PHONE_SIZE - 1; i++)
        if (s.phoneNum[i] < '0' || s.phoneNum[i] > '9')
            return 0;
    if (s.name[0] == '\0' || s.address[0] == '\0')
        return 0;
    if (strchr(s.name, ';') != NULL || strchr(s.address, ';') != NULL)
        return 0;
    return 1;
}

static int indexPosition(SubscriberFile *sf, char *phone)
{
    int low = 0, high = sf->tabSize - 1, mid;

    while (low <= high) {
        mid = (low + high) / 2;
        if (strcmp(sf->tab[mid].key, phone) < 0)
            low = mid + 1;
        else
            high = mid - 1;
    }
    if (low == sf->tabSize && low > 0)
        low--;
    return low;
}

static void addIndexEntry(SubscriberFile *sf, int k, char *key, int block)
{
    int i;

    for (i = sf->tabSize; i > k; i--)
        sf->tab[i] = sf->tab[i - 1];
    strcpy(sf->tab[k].key, key);
    sf->tab[k].block = block;
    sf->tabSize++;
}

static void removeIndexEntry(SubscriberFile *sf, int k)
{
    int i;

    for (i = k; i < sf->tabSize - 1; i++)
        sf->tab[i] = sf->tab[i + 1];
    sf->tabSize--;
}

static void loadIndex(SubscriberFile *sf)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    int b, n;

    sf->tabSize = 0;
    b = getHeader(&sf->data, H_HEAD);
    while (b != -1) {
        ReadBlock(&sf->data, b, &buf);
        n = unpackBlock(&buf, t);
        addIndexEntry(sf, sf->tabSize, t[n - 1].phoneNum, b);
        b = buf.next;
    }
}

static void saveRecords(SubscriberFile *sf, int k, Block *buf, Subscriber t[], int n)
{
    Block prev, other;
    int b, newBlock, i, m, total = 0, half = 0;

    b = sf->tab[k].block;

    if (n == 0) {
        if (k > 0) {
            ReadBlock(&sf->data, sf->tab[k - 1].block, &prev);
            prev.next = buf->next;
            WriteBlock(&sf->data, sf->tab[k - 1].block, &prev);
        } else {
            SetHeader(&sf->data, H_HEAD, buf->next);
        }
        if (getHeader(&sf->data, H_TAIL) == b)
            SetHeader(&sf->data, H_TAIL, k > 0 ? sf->tab[k - 1].block : -1);
        FreeBlock(&sf->data, b);
        removeIndexEntry(sf, k);
        return;
    }

    for (i = 0; i < n; i++)
        total += recordSize(t[i]);

    if (total <= DATA_SIZE) {
        packBlock(buf, t, n);
        WriteBlock(&sf->data, b, buf);
        strcpy(sf->tab[k].key, t[n - 1].phoneNum);
        return;
    }

    m = 0;
    while (half + recordSize(t[m]) <= total / 2) {
        half += recordSize(t[m]);
        m++;
    }

    newBlock = AllocBlock(&sf->data);
    memset(&other, 0, sizeof(Block));
    packBlock(&other, t + m, n - m);
    other.next = buf->next;
    packBlock(buf, t, m);
    buf->next = newBlock;

    WriteBlock(&sf->data, newBlock, &other);
    WriteBlock(&sf->data, b, buf);

    strcpy(sf->tab[k].key, t[m - 1].phoneNum);
    addIndexEntry(sf, k + 1, t[n - 1].phoneNum, newBlock);

    if (getHeader(&sf->data, H_TAIL) == b)
        SetHeader(&sf->data, H_TAIL, newBlock);
}

static int childPosition(NameNode *node, char *key)
{
    int i = 0;

    while (i < node->n && strcmp(node->key[i], key) <= 0)
        i++;
    return i;
}

static void shortestPrefix(char *left, char *right, char *result)
{
    int i = 0;

    while (left[i] != '\0' && left[i] == right[i])
        i++;
    strncpy(result, right, i + 1);
    result[i + 1] = '\0';
}

static int treeInsert(File *file, int b, char *key, char *up, int *right)
{
    Block buf, other;
    NameNode *node = (NameNode *)buf.data;
    NameNode *brother = (NameNode *)other.data;
    char sep[KEY_SIZE];
    int i, pos, mid, child, newChild;

    ReadBlock(file, b, &buf);
    pos = childPosition(node, key);

    if (node->leaf) {
        for (i = node->n; i > pos; i--)
            strcpy(node->key[i], node->key[i - 1]);
        strcpy(node->key[pos], key);
    } else {
        child = node->child[pos];
        if (!treeInsert(file, child, key, sep, &newChild))
            return 0;
        for (i = node->n; i > pos; i--) {
            strcpy(node->key[i], node->key[i - 1]);
            node->child[i + 1] = node->child[i];
        }
        strcpy(node->key[pos], sep);
        node->child[pos + 1] = newChild;
    }
    node->n++;

    if (node->n < MAX_KEYS) {
        WriteBlock(file, b, &buf);
        return 0;
    }

    mid = node->n / 2;
    *right = AllocBlock(file);
    memset(&other, 0, sizeof(Block));
    brother->leaf = node->leaf;

    if (node->leaf) {
        for (i = mid; i < node->n; i++)
            strcpy(brother->key[i - mid], node->key[i]);
        brother->n = node->n - mid;
        other.next = buf.next;
        buf.next = *right;
        shortestPrefix(node->key[mid - 1], brother->key[0], up);
    } else {
        strcpy(up, node->key[mid]);
        for (i = mid + 1; i < node->n; i++)
            strcpy(brother->key[i - mid - 1], node->key[i]);
        for (i = mid + 1; i <= node->n; i++)
            brother->child[i - mid - 1] = node->child[i];
        brother->n = node->n - mid - 1;
        other.next = -1;
    }
    node->n = mid;

    WriteBlock(file, *right, &other);
    WriteBlock(file, b, &buf);
    return 1;
}

static void addName(File *file, char *key)
{
    Block buf;
    NameNode *node = (NameNode *)buf.data;
    char up[KEY_SIZE];
    int root, right, newRoot;

    root = getHeader(file, H_ROOT);

    if (root == -1) {
        root = AllocBlock(file);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        node->leaf = 1;
        node->n = 1;
        strcpy(node->key[0], key);
        WriteBlock(file, root, &buf);
        SetHeader(file, H_ROOT, root);
    } else if (treeInsert(file, root, key, up, &right)) {
        newRoot = AllocBlock(file);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        node->leaf = 0;
        node->n = 1;
        strcpy(node->key[0], up);
        node->child[0] = root;
        node->child[1] = right;
        WriteBlock(file, newRoot, &buf);
        SetHeader(file, H_ROOT, newRoot);
    }

    SetHeader(file, H_NBRECORDS, getHeader(file, H_NBRECORDS) + 1);
}

static int findLeaf(File *file, char *key, Block *buf)
{
    NameNode *node = (NameNode *)buf->data;
    int b;

    b = getHeader(file, H_ROOT);
    if (b == -1)
        return -1;

    ReadBlock(file, b, buf);
    while (!node->leaf) {
        b = node->child[childPosition(node, key)];
        ReadBlock(file, b, buf);
    }
    return b;
}

static void removeName(File *file, char *key)
{
    Block buf;
    NameNode *node = (NameNode *)buf.data;
    int b, i;

    b = findLeaf(file, key, &buf);
    if (b == -1)
        return;

    for (i = 0; i < node->n; i++) {
        if (strcmp(node->key[i], key) == 0) {
            for (; i < node->n - 1; i++)
                strcpy(node->key[i], node->key[i + 1]);
            node->n--;
            WriteBlock(file, b, &buf);
            SetHeader(file, H_NBRECORDS, getHeader(file, H_NBRECORDS) - 1);
            return;
        }
    }
}

int openSubscribers(SubscriberFile *sf, char *dataName, char *treeName, char mode)
{
    if (!openFile(&sf->data, dataName, mode))
        return 0;
    if (!openFile(&sf->names, treeName, mode)) {
        closeFile(&sf->data);
        return 0;
    }
    loadIndex(sf);
    return 1;
}

void closeSubscribers(SubscriberFile *sf)
{
    closeFile(&sf->data);
    closeFile(&sf->names);
}

int searchSubscriber(SubscriberFile *sf, char *phone, Subscriber *s)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    int i, n;

    if (sf->tabSize == 0)
        return 0;

    ReadBlock(&sf->data, sf->tab[indexPosition(sf, phone)].block, &buf);
    n = unpackBlock(&buf, t);

    for (i = 0; i < n; i++) {
        if (strcmp(t[i].phoneNum, phone) == 0) {
            *s = t[i];
            return 1;
        }
    }
    return 0;
}

int insertSubscriber(SubscriberFile *sf, Subscriber s)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    char key[KEY_SIZE];
    int i, j, k, n, b;

    if (!validSubscriber(s) || sf->tabSize == MAX_INDEX)
        return 0;

    if (sf->tabSize == 0) {
        b = AllocBlock(&sf->data);
        memset(&buf, 0, sizeof(Block));
        packBlock(&buf, &s, 1);
        buf.next = -1;
        WriteBlock(&sf->data, b, &buf);
        SetHeader(&sf->data, H_HEAD, b);
        SetHeader(&sf->data, H_TAIL, b);
        addIndexEntry(sf, 0, s.phoneNum, b);
    } else {
        k = indexPosition(sf, s.phoneNum);
        ReadBlock(&sf->data, sf->tab[k].block, &buf);
        n = unpackBlock(&buf, t);

        i = 0;
        while (i < n && strcmp(t[i].phoneNum, s.phoneNum) < 0)
            i++;
        if (i < n && strcmp(t[i].phoneNum, s.phoneNum) == 0)
            return 0;

        for (j = n; j > i; j--)
            t[j] = t[j - 1];
        t[i] = s;
        saveRecords(sf, k, &buf, t, n + 1);
    }

    SetHeader(&sf->data, H_NBRECORDS, getHeader(&sf->data, H_NBRECORDS) + 1);
    sprintf(key, "%s;%s", s.name, s.phoneNum);
    addName(&sf->names, key);
    return 1;
}

int deleteSubscriber(SubscriberFile *sf, char *phone)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    char key[KEY_SIZE];
    int i, k, n;

    if (sf->tabSize == 0)
        return 0;

    k = indexPosition(sf, phone);
    ReadBlock(&sf->data, sf->tab[k].block, &buf);
    n = unpackBlock(&buf, t);

    i = 0;
    while (i < n && strcmp(t[i].phoneNum, phone) != 0)
        i++;
    if (i == n)
        return 0;

    sprintf(key, "%s;%s", t[i].name, t[i].phoneNum);

    for (; i < n - 1; i++)
        t[i] = t[i + 1];
    saveRecords(sf, k, &buf, t, n - 1);

    SetHeader(&sf->data, H_NBRECORDS, getHeader(&sf->data, H_NBRECORDS) - 1);
    removeName(&sf->names, key);
    return 1;
}

int updateSubscriber(SubscriberFile *sf, Subscriber s)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    char oldKey[KEY_SIZE], newKey[KEY_SIZE];
    int i, k, n;

    if (!validSubscriber(s) || sf->tabSize == 0 || sf->tabSize == MAX_INDEX)
        return 0;

    k = indexPosition(sf, s.phoneNum);
    ReadBlock(&sf->data, sf->tab[k].block, &buf);
    n = unpackBlock(&buf, t);

    i = 0;
    while (i < n && strcmp(t[i].phoneNum, s.phoneNum) != 0)
        i++;
    if (i == n)
        return 0;

    sprintf(oldKey, "%s;%s", t[i].name, t[i].phoneNum);
    sprintf(newKey, "%s;%s", s.name, s.phoneNum);
    t[i] = s;
    saveRecords(sf, k, &buf, t, n);

    if (strcmp(oldKey, newKey) != 0) {
        removeName(&sf->names, oldKey);
        addName(&sf->names, newKey);
    }
    return 1;
}

int findByName(SubscriberFile *sf, char *name, char phones[][PHONE_SIZE], int max)
{
    Block buf;
    NameNode *node = (NameNode *)buf.data;
    char prefix[KEY_SIZE];
    int i, len, count = 0;

    if (strlen(name) >= NAME_SIZE)
        return 0;

    sprintf(prefix, "%s;", name);
    len = strlen(prefix);

    if (findLeaf(&sf->names, prefix, &buf) == -1)
        return 0;

    while (1) {
        for (i = 0; i < node->n; i++) {
            if (strncmp(node->key[i], prefix, len) == 0) {
                if (count < max)
                    strcpy(phones[count++], node->key[i] + len);
            } else if (strcmp(node->key[i], prefix) > 0) {
                return count;
            }
        }
        if (buf.next == -1)
            return count;
        ReadBlock(&sf->names, buf.next, &buf);
    }
}

void generateSubscribers(SubscriberFile *sf, int n)
{
    char *first[] = {"Amine", "Sara", "Yacine", "Lina", "Karim", "Nadia", "Sofiane", "Amel"};
    char *last[] = {"Benali", "Boudiaf", "Cherif", "Haddad", "Mansouri", "Saadi", "Toumi", "Ziani"};
    char *city[] = {"Alger", "Oran", "Constantine", "Annaba", "Setif", "Blida"};
    Subscriber s;
    int i, count = 0;

    while (count < n) {
        s.phoneNum[0] = '0';
        s.phoneNum[1] = '5' + rand() % 3;
        for (i = 2; i < PHONE_SIZE - 1; i++)
            s.phoneNum[i] = '0' + rand() % 10;
        s.phoneNum[PHONE_SIZE - 1] = '\0';
        s.balance = rand() % 5001;
        sprintf(s.name, "%s %s", first[rand() % 8], last[rand() % 8]);
        sprintf(s.address, "%d Rue %d, %s", 1 + rand() % 200, 1 + rand() % 50, city[rand() % 6]);
        if (insertSubscriber(sf, s))
            count++;
        else if (sf->tabSize == MAX_INDEX)
            break;
    }
}

void displaySubscribers(SubscriberFile *sf)
{
    Block buf;
    Subscriber t[MAX_SUB_BLOCK];
    int b, i, n;

    b = getHeader(&sf->data, H_HEAD);
    while (b != -1) {
        ReadBlock(&sf->data, b, &buf);
        n = unpackBlock(&buf, t);
        printf("Block %d (%d records, %d bytes, next %d)\n", b, n, buf.used, buf.next);
        for (i = 0; i < n; i++)
            printf("  %s  %d DA  %s  %s\n",
                   t[i].phoneNum, t[i].balance, t[i].name, t[i].address);
        b = buf.next;
    }
}

void displaySubscribersInfo(SubscriberFile *sf)
{
    Block buf;
    NameNode *node = (NameNode *)buf.data;
    int b, i, used = 0, height = 0;

    for (i = 0; i < sf->tabSize; i++) {
        ReadBlock(&sf->data, sf->tab[i].block, &buf);
        used += buf.used;
    }

    printf("Subscribers file (LOVnS)\n");
    printf("Blocks in use: %d\n", sf->tabSize);
    printf("Records: %d\n", getHeader(&sf->data, H_NBRECORDS));
    printf("First block: %d  Last block: %d\n",
           getHeader(&sf->data, H_HEAD), getHeader(&sf->data, H_TAIL));
    if (sf->tabSize > 0)
        printf("Load factor: %.1f%%\n", 100.0 * used / (sf->tabSize * DATA_SIZE));

    printf("\nTable index on phoneNum (%d entries)\n", sf->tabSize);
    for (i = 0; i < sf->tabSize; i++)
        printf("  %s -> block %d\n", sf->tab[i].key, sf->tab[i].block);

    b = getHeader(&sf->names, H_ROOT);
    while (b != -1) {
        ReadBlock(&sf->names, b, &buf);
        height++;
        b = node->leaf ? -1 : node->child[0];
    }

    printf("\nPrefix B+ tree on name\n");
    printf("Nodes: %d\n", getHeader(&sf->names, H_NBBLOCKS));
    printf("Keys: %d\n", getHeader(&sf->names, H_NBRECORDS));
    printf("Height: %d\n", height);
}
