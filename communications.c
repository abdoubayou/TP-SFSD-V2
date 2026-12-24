#include "communications.h"

long long dateValue(char *date)
{
    int d, m, y, h, mi, s;
    long long v;

    if (strlen(date) != DATE_SIZE - 1)
        return -1;
    if (sscanf(date, "%2d-%2d-%4d %2d:%2d:%2d", &d, &m, &y, &h, &mi, &s) != 6)
        return -1;
    if (d < 1 || d > 31 || m < 1 || m > 12 || y < 1)
        return -1;
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 59)
        return -1;

    v = y;
    v = v * 100 + m;
    v = v * 100 + d;
    v = v * 100 + h;
    v = v * 100 + mi;
    v = v * 100 + s;
    return v;
}

int compareEntry(Entry a, Entry b)
{
    int c;

    c = strcmp(a.phoneNum, b.phoneNum);
    if (c != 0)
        return c;
    if (a.block != b.block)
        return a.block - b.block;
    return a.pos - b.pos;
}

void resetTree(File *file)
{
    SetHeader(file, H_NBBLOCKS, 0);
    SetHeader(file, H_NBRECORDS, 0);
    SetHeader(file, H_ROOT, -1);
    SetHeader(file, H_FREE, -1);
}

int treeHeight(File *file)
{
    Block buf;
    TreeNode *node = (TreeNode *)buf.data;
    int b, height = 0;

    b = getHeader(file, H_ROOT);
    while (b != -1) {
        ReadBlock(file, b, &buf);
        height++;
        if (node->leaf)
            b = -1;
        else
            b = node->child[0];
    }
    return height;
}

static int btreeInsert(File *file, int b, Entry e, Entry *up, int *right)
{
    Block buf, other;
    TreeNode *node = (TreeNode *)buf.data;
    TreeNode *brother = (TreeNode *)other.data;
    Entry middle;
    int i, pos, mid, newChild;

    ReadBlock(file, b, &buf);

    pos = 0;
    while (pos < node->n && compareEntry(node->e[pos], e) < 0)
        pos++;

    if (node->leaf) {
        for (i = node->n; i > pos; i--)
            node->e[i] = node->e[i - 1];
        node->e[pos] = e;
    } else {
        if (!btreeInsert(file, node->child[pos], e, &middle, &newChild))
            return 0;
        for (i = node->n; i > pos; i--) {
            node->e[i] = node->e[i - 1];
            node->child[i + 1] = node->child[i];
        }
        node->e[pos] = middle;
        node->child[pos + 1] = newChild;
    }
    node->n++;

    if (node->n < MAX_ENTRIES) {
        WriteBlock(file, b, &buf);
        return 0;
    }

    mid = node->n / 2;
    *up = node->e[mid];
    *right = AllocBlock(file);
    memset(&other, 0, sizeof(Block));
    other.next = -1;
    brother->leaf = node->leaf;
    brother->n = node->n - mid - 1;

    for (i = 0; i < brother->n; i++)
        brother->e[i] = node->e[mid + 1 + i];
    if (!node->leaf)
        for (i = 0; i <= brother->n; i++)
            brother->child[i] = node->child[mid + 1 + i];
    node->n = mid;

    WriteBlock(file, *right, &other);
    WriteBlock(file, b, &buf);
    return 1;
}

static void btreeAdd(File *file, Entry e)
{
    Block buf;
    TreeNode *node = (TreeNode *)buf.data;
    Entry up;
    int root, right, newRoot;

    root = getHeader(file, H_ROOT);

    if (root == -1) {
        root = AllocBlock(file);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        node->leaf = 1;
        node->n = 1;
        node->e[0] = e;
        WriteBlock(file, root, &buf);
        SetHeader(file, H_ROOT, root);
    } else if (btreeInsert(file, root, e, &up, &right)) {
        newRoot = AllocBlock(file);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        node->leaf = 0;
        node->n = 1;
        node->e[0] = up;
        node->child[0] = root;
        node->child[1] = right;
        WriteBlock(file, newRoot, &buf);
        SetHeader(file, H_ROOT, newRoot);
    }

    SetHeader(file, H_NBRECORDS, getHeader(file, H_NBRECORDS) + 1);
}

static void btreeSearch(File *file, int b, char *phone, Entry res[], int *count, int max)
{
    Block buf;
    TreeNode *node = (TreeNode *)buf.data;
    int i, c;

    ReadBlock(file, b, &buf);

    for (i = 0; i <= node->n; i++) {
        c = 1;
        if (i < node->n)
            c = strcmp(node->e[i].phoneNum, phone);

        if (c >= 0 && !node->leaf)
            btreeSearch(file, node->child[i], phone, res, count, max);

        if (i < node->n && c == 0 && *count < max) {
            res[*count] = node->e[i];
            (*count)++;
        }

        if (c > 0)
            break;
    }
}

static int findEntries(ComFile *cf, char *phone, Entry res[], int max)
{
    int root, count = 0;

    root = getHeader(&cf->tree, H_ROOT);
    if (root != -1)
        btreeSearch(&cf->tree, root, phone, res, &count, max);
    return count;
}

int openCommunications(ComFile *cf, char *dataName, char *treeName, char mode)
{
    if (!openFile(&cf->data, dataName, mode))
        return 0;
    if (!openFile(&cf->tree, treeName, mode)) {
        closeFile(&cf->data);
        return 0;
    }
    return 1;
}

void closeCommunications(ComFile *cf)
{
    closeFile(&cf->data);
    closeFile(&cf->tree);
}

int addCommunication(ComFile *cf, Communication c)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    Entry e;
    int nb, b;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    b = nb - 1;
    if (nb > 0)
        ReadBlock(&cf->data, b, &buf);

    if (nb == 0 || buf.nb == MAX_COM_BLOCK) {
        b = AllocBlock(&cf->data);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        SetHeader(&cf->data, H_TAIL, b);
    }

    c.comID = getHeader(&cf->data, H_LASTID) + 1;
    t[buf.nb] = c;

    memset(&e, 0, sizeof(Entry));
    strcpy(e.phoneNum, c.phoneNum);
    e.block = b;
    e.pos = buf.nb;

    buf.nb++;
    WriteBlock(&cf->data, b, &buf);
    SetHeader(&cf->data, H_LASTID, c.comID);
    SetHeader(&cf->data, H_NBRECORDS, getHeader(&cf->data, H_NBRECORDS) + 1);

    btreeAdd(&cf->tree, e);
    return c.comID;
}

int startCommunication(ComFile *cf, char *phone, char *start)
{
    Communication c;

    if (dateValue(start) < 0)
        return 0;

    memset(&c, 0, sizeof(Communication));
    strcpy(c.phoneNum, phone);
    strcpy(c.start, start);
    c.status = 'O';
    return addCommunication(cf, c);
}

int endCommunication(ComFile *cf, char *phone, int comID, char *end, char status)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    Entry res[500];
    int i, n, last = -1;

    if (status != 'T' && status != 'D')
        return 0;
    if (dateValue(end) < 0)
        return 0;

    n = findEntries(cf, phone, res, 500);

    for (i = 0; i < n; i++) {
        if (res[i].block != last) {
            ReadBlock(&cf->data, res[i].block, &buf);
            last = res[i].block;
        }
        if (t[res[i].pos].comID == comID) {
            if (t[res[i].pos].status != 'O')
                return 0;
            if (dateValue(end) < dateValue(t[res[i].pos].start))
                return 0;
            t[res[i].pos].status = status;
            strcpy(t[res[i].pos].end, end);
            WriteBlock(&cf->data, last, &buf);
            return 1;
        }
    }
    return 0;
}

int purgeCommunications(ComFile *cf, char *limit)
{
    Block in, out;
    Communication *t = (Communication *)in.data;
    Communication *u = (Communication *)out.data;
    Entry e;
    long long lim;
    int i, j, nb, outBlock = 0, kept = 0, removed = 0;

    lim = dateValue(limit);
    if (lim < 0)
        return -1;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    memset(&out, 0, sizeof(Block));
    out.next = -1;

    for (i = 0; i < nb; i++) {
        ReadBlock(&cf->data, i, &in);
        for (j = 0; j < in.nb; j++) {
            if (t[j].status != 'O' && dateValue(t[j].end) < lim) {
                removed++;
                continue;
            }
            u[out.nb] = t[j];
            out.nb++;
            kept++;
            if (out.nb == MAX_COM_BLOCK) {
                if (removed > 0)
                    WriteBlock(&cf->data, outBlock, &out);
                outBlock++;
                memset(&out, 0, sizeof(Block));
                out.next = -1;
            }
        }
    }

    if (removed == 0)
        return 0;

    if (out.nb > 0) {
        WriteBlock(&cf->data, outBlock, &out);
        outBlock++;
    }

    SetHeader(&cf->data, H_NBBLOCKS, outBlock);
    SetHeader(&cf->data, H_NBRECORDS, kept);
    SetHeader(&cf->data, H_TAIL, outBlock - 1);

    resetTree(&cf->tree);
    for (i = 0; i < outBlock; i++) {
        ReadBlock(&cf->data, i, &in);
        for (j = 0; j < in.nb; j++) {
            memset(&e, 0, sizeof(Entry));
            strcpy(e.phoneNum, t[j].phoneNum);
            e.block = i;
            e.pos = j;
            btreeAdd(&cf->tree, e);
        }
    }
    return removed;
}

int getHistory(ComFile *cf, char *phone, Communication list[], int max)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    Entry res[500];
    int i, n, last = -1, count = 0;

    n = findEntries(cf, phone, res, 500);

    for (i = 0; i < n && count < max; i++) {
        if (res[i].block != last) {
            ReadBlock(&cf->data, res[i].block, &buf);
            last = res[i].block;
        }
        list[count] = t[res[i].pos];
        count++;
    }
    return count;
}

int getOngoing(ComFile *cf, Communication list[], int max)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    int i, j, nb, count = 0;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    for (i = 0; i < nb; i++) {
        ReadBlock(&cf->data, i, &buf);
        for (j = 0; j < buf.nb; j++) {
            if (t[j].status == 'O' && count < max) {
                list[count] = t[j];
                count++;
            }
        }
    }
    return count;
}

void printCommunication(Communication c)
{
    if (c.status == 'O')
        printf("  #%d  %s  start: %s  status: O\n", c.comID, c.phoneNum, c.start);
    else
        printf("  #%d  %s  start: %s  end: %s  status: %c\n",
               c.comID, c.phoneNum, c.start, c.end, c.status);
}

void displayCommunications(ComFile *cf)
{
    Block buf;
    Communication *t = (Communication *)buf.data;
    int i, j, nb;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    for (i = 0; i < nb; i++) {
        ReadBlock(&cf->data, i, &buf);
        printf("Block %d (%d records)\n", i, buf.nb);
        for (j = 0; j < buf.nb; j++)
            printCommunication(t[j]);
    }
}

void displayCommunicationsInfo(ComFile *cf)
{
    int nb, n;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    n = getHeader(&cf->data, H_NBRECORDS);

    printf("Communications file (TnOF)\n");
    printf("Blocks: %d\n", nb);
    printf("Records: %d\n", n);
    printf("Records per block: %d\n", MAX_COM_BLOCK);
    if (nb > 0)
        printf("Load factor: %.1f%%\n", 100.0 * n / (nb * MAX_COM_BLOCK));

    printf("\nB tree on phoneNum\n");
    printf("Nodes: %d\n", getHeader(&cf->tree, H_NBBLOCKS));
    printf("Keys: %d\n", getHeader(&cf->tree, H_NBRECORDS));
    printf("Height: %d\n", treeHeight(&cf->tree));
}
