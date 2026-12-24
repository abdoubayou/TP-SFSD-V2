#include "connections.h"

static int childIndex(TreeNode *node, Entry e)
{
    int i = 0;

    while (i < node->n && compareEntry(node->e[i], e) <= 0)
        i++;
    return i;
}

static int bplusInsert(File *file, int b, Entry e, Entry *up, int *right)
{
    Block buf, other;
    TreeNode *node = (TreeNode *)buf.data;
    TreeNode *brother = (TreeNode *)other.data;
    Entry middle;
    int i, pos, mid, newChild;

    ReadBlock(file, b, &buf);
    pos = childIndex(node, e);

    if (node->leaf) {
        for (i = node->n; i > pos; i--)
            node->e[i] = node->e[i - 1];
        node->e[pos] = e;
    } else {
        if (!bplusInsert(file, node->child[pos], e, &middle, &newChild))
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
    brother->leaf = node->leaf;

    if (node->leaf) {
        brother->n = node->n - mid;
        for (i = 0; i < brother->n; i++)
            brother->e[i] = node->e[mid + i];
        other.next = buf.next;
        buf.next = *right;
    } else {
        brother->n = node->n - mid - 1;
        for (i = 0; i < brother->n; i++)
            brother->e[i] = node->e[mid + 1 + i];
        for (i = 0; i <= brother->n; i++)
            brother->child[i] = node->child[mid + 1 + i];
        other.next = -1;
    }
    node->n = mid;

    WriteBlock(file, *right, &other);
    WriteBlock(file, b, &buf);
    return 1;
}

static void bplusAdd(File *file, Entry e)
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
    } else if (bplusInsert(file, root, e, &up, &right)) {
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

static int findEntries(File *file, char *phone, Entry res[], int max)
{
    Block buf;
    TreeNode *node = (TreeNode *)buf.data;
    Entry key;
    int b, i, c, count = 0;

    b = getHeader(file, H_ROOT);
    if (b == -1)
        return 0;

    memset(&key, 0, sizeof(Entry));
    strcpy(key.phoneNum, phone);
    key.block = -1;
    key.pos = -1;

    ReadBlock(file, b, &buf);
    while (!node->leaf) {
        b = node->child[childIndex(node, key)];
        ReadBlock(file, b, &buf);
    }

    while (1) {
        for (i = 0; i < node->n; i++) {
            c = strcmp(node->e[i].phoneNum, phone);
            if (c > 0)
                return count;
            if (c == 0 && count < max) {
                res[count] = node->e[i];
                count++;
            }
        }
        if (buf.next == -1)
            return count;
        ReadBlock(file, buf.next, &buf);
    }
}

int openConnections(ConFile *cf, char *dataName, char *treeName, char mode)
{
    if (!openFile(&cf->data, dataName, mode))
        return 0;
    if (!openFile(&cf->tree, treeName, mode)) {
        closeFile(&cf->data);
        return 0;
    }
    return 1;
}

void closeConnections(ConFile *cf)
{
    closeFile(&cf->data);
    closeFile(&cf->tree);
}

int insertConnection(ConFile *cf, Connection c)
{
    Block buf;
    Connection *t = (Connection *)buf.data;
    Entry e;
    int nb, b;

    if (dateValue(c.timestamp) < 0)
        return 0;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    b = nb - 1;
    if (nb > 0)
        ReadBlock(&cf->data, b, &buf);

    if (nb == 0 || buf.nb == MAX_CON_BLOCK) {
        b = AllocBlock(&cf->data);
        memset(&buf, 0, sizeof(Block));
        buf.next = -1;
        SetHeader(&cf->data, H_TAIL, b);
    }

    t[buf.nb] = c;

    memset(&e, 0, sizeof(Entry));
    strcpy(e.phoneNum, c.phoneNum);
    e.block = b;
    e.pos = buf.nb;

    buf.nb++;
    WriteBlock(&cf->data, b, &buf);
    SetHeader(&cf->data, H_NBRECORDS, getHeader(&cf->data, H_NBRECORDS) + 1);

    bplusAdd(&cf->tree, e);
    return 1;
}

int lastConnection(ConFile *cf, char *phone, Connection *c)
{
    Block buf;
    Connection *t = (Connection *)buf.data;
    Entry res[500];
    long long best = -1, v;
    int i, n, last = -1;

    n = findEntries(&cf->tree, phone, res, 500);

    for (i = 0; i < n; i++) {
        if (res[i].block != last) {
            ReadBlock(&cf->data, res[i].block, &buf);
            last = res[i].block;
        }
        v = dateValue(t[res[i].pos].timestamp);
        if (v >= best) {
            best = v;
            *c = t[res[i].pos];
        }
    }
    return n > 0;
}

static int isActive(char *phone, Communication ongoing[], int nbOngoing)
{
    int i;

    for (i = 0; i < nbOngoing; i++)
        if (strcmp(ongoing[i].phoneNum, phone) == 0)
            return 1;
    return 0;
}

int purgeConnections(ConFile *cf, char *limit, Communication ongoing[], int nbOngoing)
{
    Block in, out;
    Connection *t = (Connection *)in.data;
    Connection *u = (Connection *)out.data;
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
            if (dateValue(t[j].timestamp) < lim && !isActive(t[j].phoneNum, ongoing, nbOngoing)) {
                removed++;
                continue;
            }
            u[out.nb] = t[j];
            out.nb++;
            kept++;
            if (out.nb == MAX_CON_BLOCK) {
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
            bplusAdd(&cf->tree, e);
        }
    }
    return removed;
}

void displayConnections(ConFile *cf)
{
    Block buf;
    Connection *t = (Connection *)buf.data;
    int i, j, nb;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    for (i = 0; i < nb; i++) {
        ReadBlock(&cf->data, i, &buf);
        printf("Block %d (%d records)\n", i, buf.nb);
        for (j = 0; j < buf.nb; j++)
            printf("  %s  %s  position: (%d, %d)  station: %d\n",
                   t[j].timestamp, t[j].phoneNum, t[j].x, t[j].y, t[j].stID);
    }
}

void displayConnectionsInfo(ConFile *cf)
{
    int nb, n;

    nb = getHeader(&cf->data, H_NBBLOCKS);
    n = getHeader(&cf->data, H_NBRECORDS);

    printf("Connections file (TnOF)\n");
    printf("Blocks: %d\n", nb);
    printf("Records: %d\n", n);
    printf("Records per block: %d\n", MAX_CON_BLOCK);
    if (nb > 0)
        printf("Load factor: %.1f%%\n", 100.0 * n / (nb * MAX_CON_BLOCK));

    printf("\nB+ tree on phoneNum\n");
    printf("Nodes: %d\n", getHeader(&cf->tree, H_NBBLOCKS));
    printf("Keys: %d\n", getHeader(&cf->tree, H_NBRECORDS));
    printf("Height: %d\n", treeHeight(&cf->tree));
}
