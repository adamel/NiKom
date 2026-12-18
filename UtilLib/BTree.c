#include "NiKomCompat.h"
#ifdef NIKOM_AMIGA
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#else
#include "PlatformExec.h"
#include "PlatformSync.h"
#include "PlatformDOS.h"
#include "NiKomList.h"
#include "PlatformString.h"
#include "NiKomEndian.h"
#endif
#include <stdio.h>
#include <string.h>
#include <stdlib.h> // Remove
#include "DiskMem.h"

#include "BTree.h"

struct BTreeMetadata {
  int keysPerNode, keySize, valueSize, nodeSize, rootBlock;
};

struct BTree {
  struct BTreeMetadata md;
  int memNodeSize;
  struct DiskMem *diskMem;
  struct BNode *root;
  char path[100];
};

struct BNode {
  int diskMemBlock;
  char noofKeys, isLeaf;
  // Followed by
  // keysPerNode * (keySize + vakueSize) bytes for key/value data
  // (keysPerNode + 1) * 4 bytes for child pointers
};

#define BTREE_DISK_HDR_SIZE 6
#define BTREE_DISK_NODESIZE(md) (BTREE_DISK_HDR_SIZE \
                                  + (md).keysPerNode * ((md).keySize + (md).valueSize) \
                                  + ((md).keysPerNode + 1) * 4)
#define BTREE_MEM_NODESIZE(md) ((int)(sizeof(struct BNode) \
                                  + (md).keysPerNode * ((md).keySize + (md).valueSize) \
                                  + ((md).keysPerNode + 1) * sizeof(int)))
#define BTREE_KEYPTR(tree, node, keyIndex) (((char *)node) \
                                            + sizeof(struct BNode)      \
                                            + (tree->md.keySize + tree->md.valueSize) * (keyIndex))
#define BTREE_VALUEPTR(tree, node, keyIndex) (((char *)node) \
                                              + sizeof(struct BNode) \
                                              + (tree->md.keySize + tree->md.valueSize) * (keyIndex) \
                                              + tree->md.keySize)
#define BTREE_CHILDPTR(tree, node, childIndex) ((int *) \
                                                (((char *)node) \
                                                 + sizeof(struct BNode) \
                                                 + tree->md.keysPerNode * (tree->md.keySize + tree->md.valueSize) \
                                                 + sizeof(int) * (childIndex)))

static int debugKeyFormat = 0;

int saveMetadata(char *path, struct BTreeMetadata *md) {
  BPTR fh;
  char fileName[100];

  sprintf(fileName, "%s.btree", path);
  if((fh = Open(fileName, MODE_NEWFILE)) == NULL) {
    return 0;
  }
#ifdef NIKOM_AMIGA
  if(Write(fh, md, sizeof(struct BTreeMetadata)) != sizeof(struct BTreeMetadata)) {
    Close(fh);
    return 0;
  }
#else
  {
    uint8_t buf[20];
    NiKomPutBE32(buf + 0, (uint32_t)md->keysPerNode);
    NiKomPutBE32(buf + 4, (uint32_t)md->keySize);
    NiKomPutBE32(buf + 8, (uint32_t)md->valueSize);
    NiKomPutBE32(buf + 12, (uint32_t)md->nodeSize);
    NiKomPutBE32(buf + 16, (uint32_t)md->rootBlock);
    if(Write(fh, buf, 20) != 20) {
      Close(fh);
      return 0;
    }
  }
#endif
  Close(fh);
  return 1;
}

#ifndef NIKOMLIB
char *formatKeyString(void *key, struct BTree *tree) {
  static NIKOM_TLS char buf[200];
  switch(debugKeyFormat) {
  case BTREE_DBG_KEY_STRING:
    memcpy(buf, key, tree->md.keySize);
    buf[tree->md.keySize] = '\0';
    break;
  case BTREE_DBG_KEY_INT:
    sprintf(buf, "%d", *((int *)key));
    break;
  default:
    strcpy(buf, "<Invalid key format>");
  }
  return buf;
}

char *formatValueString(void *value, struct BTree *tree) {
  int i, *intValue = value;
  static NIKOM_TLS char buf[200]; 
  char tmp[20];

  buf[0] = '\0';
  for(i = 0; i < (tree->md.valueSize / sizeof(int)); i++) {
    sprintf(tmp, "%d ", intValue[i]);
    strcat(buf, tmp);
  }
  return buf;
}
#endif

void printNode(struct BTree *tree, struct BNode *node, char *header) {
#ifndef NIKOMLIB
  int i;

  if(debugKeyFormat == 0) {
    return;
  }

  if(node->noofKeys > tree->md.keysPerNode || node->noofKeys < 0) {
    printf("%s XXXXXXXXXXX Node has invalid number of keys (%d)\n", header, node->noofKeys);
    exit(0);
  }
  printf("\n%s -----------------------\n", header);
  printf("Node: diskMemBlock = %d   noofKeys = %d   isLeaf = %d\n", node->diskMemBlock, node->noofKeys, node->isLeaf);
  for(i = 0; i < node->noofKeys; i++) {
    printf("Key %d: '%s' -> %s\n", i,
           formatKeyString(BTREE_KEYPTR(tree, node, i), tree),
           formatValueString(BTREE_VALUEPTR(tree, node, i), tree));
  }
  if(!node->isLeaf) {
    for(i = 0; i <= node->noofKeys; i++) {
      printf("Child %d: %d\n", i, *BTREE_CHILDPTR(tree, node, i));
    }
  }
  printf("\n");
#endif
}

void printDebugString(char *str) {
#ifndef NIKOMLIB
  if(debugKeyFormat != 0) {
    printf("### %s\n", str);
  }
#endif
}

struct BNode *allocateNode(struct BTree *tree) {
  struct BNode *node;
  if((node = AllocMem(tree->memNodeSize, MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    return NULL;
  }
  if((node->diskMemBlock = AllocateDiskMemBlock(tree->diskMem)) == -1) {
    FreeMem(node, tree->memNodeSize);
    return NULL;
  }
  return node;
}

struct BNode *readNode(struct BTree *tree, int block) {
  struct BNode *node;
#ifndef NIKOM_AMIGA
  uint8_t *diskBuf;
  int kvBytes, i;
#endif

  if((node = AllocMem(tree->memNodeSize, MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    return NULL;
  }

#ifdef NIKOM_AMIGA
  if(!ReadDiskMemBlock(tree->diskMem, block, node)) {
    FreeMem(node, tree->memNodeSize);
    return NULL;
  }
#else
  if((diskBuf = AllocMem(tree->md.nodeSize, MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    FreeMem(node, tree->memNodeSize);
    return NULL;
  }
  if(!ReadDiskMemBlock(tree->diskMem, block, diskBuf)) {
    FreeMem(diskBuf, tree->md.nodeSize);
    FreeMem(node, tree->memNodeSize);
    return NULL;
  }
  node->diskMemBlock = (int)(int32_t)NiKomGetBE32(diskBuf);
  node->noofKeys = (char)diskBuf[4];
  node->isLeaf = (char)diskBuf[5];
  kvBytes = tree->md.keysPerNode * (tree->md.keySize + tree->md.valueSize);
  memcpy(BTREE_KEYPTR(tree, node, 0), diskBuf + BTREE_DISK_HDR_SIZE, (size_t)kvBytes);
  for(i = 0; i <= tree->md.keysPerNode; i++) {
    *BTREE_CHILDPTR(tree, node, i) =
      (int)(int32_t)NiKomGetBE32(diskBuf + BTREE_DISK_HDR_SIZE + kvBytes + i * 4);
  }
  FreeMem(diskBuf, tree->md.nodeSize);
#endif
  if(block != node->diskMemBlock) {
    FreeMem(node, tree->memNodeSize);
    return NULL;
  }
  printNode(tree, node, "Reading node");
  return node;
}

int writeNode(struct BTree *tree, struct BNode *node) {
#ifdef NIKOM_AMIGA
  printNode(tree, node, "Writing node");
  return WriteDiskMemBlock(tree->diskMem, node->diskMemBlock, node);
#else
  uint8_t *diskBuf;
  int kvBytes, i, ok;
  printNode(tree, node, "Writing node");
  if((diskBuf = AllocMem(tree->md.nodeSize, MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    return 0;
  }
  NiKomPutBE32(diskBuf, (uint32_t)node->diskMemBlock);
  diskBuf[4] = (uint8_t)node->noofKeys;
  diskBuf[5] = (uint8_t)node->isLeaf;
  kvBytes = tree->md.keysPerNode * (tree->md.keySize + tree->md.valueSize);
  memcpy(diskBuf + BTREE_DISK_HDR_SIZE, BTREE_KEYPTR(tree, node, 0), (size_t)kvBytes);
  for(i = 0; i <= tree->md.keysPerNode; i++) {
    NiKomPutBE32(diskBuf + BTREE_DISK_HDR_SIZE + kvBytes + i * 4,
                 (uint32_t)(*BTREE_CHILDPTR(tree, node, i)));
  }
  ok = WriteDiskMemBlock(tree->diskMem, node->diskMemBlock, diskBuf);
  FreeMem(diskBuf, tree->md.nodeSize);
  return ok;
#endif
}
              
void BTreePrintRoot(struct BTree *tree) {
#ifndef NIKOMLIB
  printf("keysPerNode: %d  keySize: %d  valueSize: %d  nodeSize: %d  rootBlock: %d\n",
         tree->md.keysPerNode, tree->md.keySize, tree->md.valueSize, tree->md.nodeSize, tree->md.rootBlock);
  printNode(tree, tree->root, "Root node");
#endif
}

void BTreePrintNodeFromBlock(struct BTree *tree, int block) {
#ifndef NIKOMLIB
  struct BNode *node;
  if((node = readNode(tree, block)) == NULL) {
    printf("Could not read node %d.\n", block);
    return;
  }
  printNode(tree, node, "Node");
  FreeMem(node, tree->memNodeSize);
#endif
}

void BTreeSetDebugMode(int keyFormat) {
  debugKeyFormat = keyFormat;
}

int BTreeCreate(char *path, int keysPerNode, int keySize, int valueSize) {
  struct BTree *tree;
  struct BNode *node;

  if(keysPerNode % 2 == 0) {
    return 0;
  }
  
  if((tree = AllocMem(sizeof(struct BTree), MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    return 0;
  }
  tree->md.keysPerNode = keysPerNode;
  tree->md.keySize = keySize;
  tree->md.valueSize = valueSize;
  tree->md.nodeSize = BTREE_DISK_NODESIZE(tree->md);
  tree->memNodeSize = BTREE_MEM_NODESIZE(tree->md);

  if(!CreateDiskMem(path, tree->md.nodeSize)) {
    FreeMem(tree, sizeof(struct BTree));
    return 0;
  }

  if((tree->diskMem = OpenDiskMem(path)) == NULL) {
    FreeMem(tree, sizeof(struct BTree));
    return 0;
  }
  if((node = allocateNode(tree)) == NULL) {
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return 0;
  }
  tree->md.rootBlock = node->diskMemBlock;

  if(!saveMetadata(path, &tree->md)) {
    FreeMem(node, tree->memNodeSize);
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return 0;
  }

  node->noofKeys = 0;
  node->isLeaf = 1;
  if(!writeNode(tree, node)) {
    FreeMem(node, tree->memNodeSize);
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return 0;
  }
  
  FreeMem(node, tree->memNodeSize);
  CloseDiskMem(tree->diskMem);
  FreeMem(tree, sizeof(struct BTree));
  return 1;
}

struct BTree *BTreeOpen(char *path) {
  struct BTree *tree;
  BPTR fh;
  char fileName[100];

  if((tree = AllocMem(sizeof(struct BTree), MEMF_CLEAR | MEMF_PUBLIC)) == NULL) {
    return NULL;
  }

  if((tree->diskMem = OpenDiskMem(path)) == NULL) {
    FreeMem(tree, sizeof(struct BTree));
    return NULL;
  }

  sprintf(fileName, "%s.btree", path);
  if((fh = Open(fileName, MODE_OLDFILE)) == NULL) {
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return NULL;
  }
#ifdef NIKOM_AMIGA
  if(Read(fh, &tree->md, sizeof(struct BTreeMetadata)) != sizeof(struct BTreeMetadata)) {
    Close(fh);
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return NULL;
  }
#else
  {
    uint8_t buf[20];
    if(Read(fh, buf, 20) != 20) {
      Close(fh);
      CloseDiskMem(tree->diskMem);
      FreeMem(tree, sizeof(struct BTree));
      return NULL;
    }
    tree->md.keysPerNode = (int)(int32_t)NiKomGetBE32(buf + 0);
    tree->md.keySize = (int)(int32_t)NiKomGetBE32(buf + 4);
    tree->md.valueSize = (int)(int32_t)NiKomGetBE32(buf + 8);
    tree->md.nodeSize = (int)(int32_t)NiKomGetBE32(buf + 12);
    tree->md.rootBlock = (int)(int32_t)NiKomGetBE32(buf + 16);
  }
#endif
  Close(fh);
  if(tree->md.keysPerNode <= 0 || tree->md.keySize <= 0 || tree->md.valueSize <= 0 ||
     tree->md.nodeSize != BTREE_DISK_NODESIZE(tree->md)) {
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return NULL;
  }
  tree->memNodeSize = BTREE_MEM_NODESIZE(tree->md);

  strcpy(tree->path, path);

  if((tree->root = readNode(tree, tree->md.rootBlock)) == NULL) {
    CloseDiskMem(tree->diskMem);
    FreeMem(tree, sizeof(struct BTree));
    return NULL;
  }

  return tree;
}

void BTreeClose(struct BTree *tree) {
  CloseDiskMem(tree->diskMem);
  FreeMem(tree->root, tree->memNodeSize);
  FreeMem(tree, sizeof(struct BTree));
}

struct BNode *splitChild(struct BTree *tree, struct BNode *parentNode, struct BNode *childNode, int insertIndex) {
  struct BNode *newNode;
  int keysToCopy, keysToMove;

  // Since keysPerNode is always odd keysToCopy is the number of keys that is both to the left
  // and to the right of the middle key. The right keys should be copied into the left slots of
  // the new node.
  keysToCopy = tree->md.keysPerNode / 2;

  // Allocate a new node and copy the right side keys and children of childNode into it.
  if((newNode = allocateNode(tree)) == NULL) {
    return NULL;
  }
  newNode->isLeaf = childNode->isLeaf;
  newNode->noofKeys = keysToCopy;
  memcpy(BTREE_KEYPTR(tree, newNode, 0),
         BTREE_KEYPTR(tree, childNode, keysToCopy + 1),
         (tree->md.keySize + tree->md.valueSize) * keysToCopy);
  if(!childNode->isLeaf) {
    memcpy(BTREE_CHILDPTR(tree, newNode, 0),
           BTREE_CHILDPTR(tree, childNode, keysToCopy + 1),
           sizeof(int) * (keysToCopy + 1));
  }
  childNode->noofKeys = keysToCopy;

  // Insert the middle key of childNode into position insertIndex in parentNode
  keysToMove = parentNode->noofKeys - insertIndex;
  if(keysToMove > 0) {
    memmove(BTREE_KEYPTR(tree, parentNode, insertIndex + 1),
            BTREE_KEYPTR(tree, parentNode, insertIndex),
            (tree->md.keySize + tree->md.valueSize) * keysToMove);
    memmove(BTREE_CHILDPTR(tree, parentNode, insertIndex + 2),
            BTREE_CHILDPTR(tree, parentNode, insertIndex + 1),
            sizeof(int) * keysToMove);
  }
  memcpy(BTREE_KEYPTR(tree, parentNode, insertIndex),
         BTREE_KEYPTR(tree, childNode, keysToCopy),
         tree->md.keySize + tree->md.valueSize);
  *BTREE_CHILDPTR(tree, parentNode, insertIndex + 1) = newNode->diskMemBlock;
  parentNode->noofKeys++;

  if(writeNode(tree, parentNode)
     && writeNode(tree, childNode)
     && writeNode(tree, newNode)) {
    return newNode;
  }
  FreeMem(newNode, tree->memNodeSize);
  return NULL;
}

int insertNonFull(struct BTree *tree, struct BNode *node, void *key, void *value) {
  struct BNode *childNode, *newChildNode = NULL, *childToUse;
  int i, childBlock, res = 1, cmpRes;
  if(node->isLeaf) {
    printDebugString("Node is a leaf node, inserting key into node.");
    for(i = 0; i < node->noofKeys; i++) {
      if(memcmp(key, BTREE_KEYPTR(tree, node, i), tree->md.keySize) == 0) {
        memcpy(BTREE_VALUEPTR(tree, node, i), value, tree->md.valueSize);
        return writeNode(tree, node);
      }
    }
    for(i = node->noofKeys - 1; i >= 0; i--) {
      if(memcmp(key, BTREE_KEYPTR(tree, node, i), tree->md.keySize) > 0) {
        break;
      }
      memcpy(BTREE_KEYPTR(tree, node, i + 1), BTREE_KEYPTR(tree, node, i), tree->md.keySize + tree->md.valueSize);
    }
    memcpy(BTREE_KEYPTR(tree, node, i + 1), key, tree->md.keySize);
    memcpy(BTREE_VALUEPTR(tree, node, i + 1), value, tree->md.valueSize);
    node->noofKeys++;
    if(!writeNode(tree, node)) {
      return 0;
    }
  } else {
    for(i = node->noofKeys - 1; i >= 0; i--) {
      cmpRes = memcmp(key, BTREE_KEYPTR(tree, node, i), tree->md.keySize);
      if(cmpRes == 0) {
        memcpy(BTREE_VALUEPTR(tree, node, i), value, tree->md.valueSize);
        return writeNode(tree, node);
      }
      if(cmpRes > 0) {
        break;
      }
    }
    childBlock = *BTREE_CHILDPTR(tree, node, i + 1);
    if((childNode = readNode(tree, childBlock)) == NULL) {
      return 0;
    }
    if(childNode->noofKeys == tree->md.keysPerNode) {
      printDebugString("Child is full, splitting it.");
      if((newChildNode = splitChild(tree, node, childNode, i + 1)) == NULL) {
        FreeMem(childNode, tree->memNodeSize);
        return 0;
      }
      childToUse = memcmp(key, BTREE_KEYPTR(tree, node, i + 1), tree->md.keySize)  < 0
        ? childNode : newChildNode;
    } else {
      childToUse = childNode;
    }
    printDebugString("Descending into child.");
    res = insertNonFull(tree, childToUse, key, value);
    FreeMem(childNode, tree->memNodeSize);
    if(newChildNode != NULL) {
      FreeMem(newChildNode, tree->memNodeSize);
    }
  }
  return res;
}

int BTreeInsert(struct BTree *tree, void *key, void *value) {
  struct BNode *newRootNode, *oldRootNode, *newChildNode;
  int res;
#ifndef NIKOM_AMIGA
  uint8_t keyBe[4];
  uint8_t valBe[256];
  if(tree->md.keySize == (int)sizeof(int)) {
    NiKomPutBE32(keyBe, (uint32_t)(*(const int *)key));
    key = keyBe;
  }
  if(tree->md.valueSize <= (int)sizeof(valBe) &&
     (tree->md.valueSize % (int)sizeof(int)) == 0) {
    int k, n = tree->md.valueSize / (int)sizeof(int);
    const int *srcInts = (const int *)value;
    for(k = 0; k < n; k++) {
      NiKomPutBE32(valBe + k * 4, (uint32_t)srcInts[k]);
    }
    value = valBe;
  }
#endif

  printDebugString("BTreeInsert() called");
  printNode(tree, tree->root, "Before BTreeInsert() - root: ");
  if(tree->root->noofKeys < tree->md.keysPerNode) {
    printDebugString("Calling insertNonFull() on root.");
    return insertNonFull(tree, tree->root, key, value);
  }

  printDebugString("The root is full, splitting it.");
  oldRootNode = tree->root;
  if((newRootNode = allocateNode(tree)) == NULL) {
    return 0;
  }
  tree->md.rootBlock = newRootNode->diskMemBlock;
  if(!saveMetadata(tree->path, &tree->md)) {
    FreeMem(newRootNode, tree->memNodeSize);
    return 0;
  }
  tree->root = newRootNode;
  newRootNode->isLeaf = 0;
  newRootNode->noofKeys = 0;
  *BTREE_CHILDPTR(tree, newRootNode, 0) = oldRootNode->diskMemBlock;

  if((newChildNode = splitChild(tree, newRootNode, oldRootNode, 0)) == NULL) {
    FreeMem(oldRootNode, tree->memNodeSize);
    return 0;
  }
  res = insertNonFull(tree, newRootNode, key, value);
  FreeMem(oldRootNode, tree->memNodeSize);
  FreeMem(newChildNode, tree->memNodeSize);
  
  return res;
}

int BTreeRemove(struct BTree *tree, void *key);

int getFromNode(struct BTree *tree, struct BNode *node, void *key, void *valueBuf);

int getFromChild(struct BTree *tree, struct BNode *node, int childIndex, void *key, void *valueBuf) {
  struct BNode *child;
  int res;
  if(node->isLeaf) {
    return 0;
  }
  if((child = readNode(tree, *BTREE_CHILDPTR(tree, node, childIndex))) == NULL) {
    return 0;
  }
  res = getFromNode(tree, child, key, valueBuf);
  FreeMem(child, tree->memNodeSize);
  return res;
}

int getFromNode(struct BTree *tree, struct BNode *node, void *key, void *valueBuf) {
  int i, cmpRes;
  for(i = 0; i < node->noofKeys; i++) {
    cmpRes = memcmp(key, BTREE_KEYPTR(tree, node, i), tree->md.keySize);
    if(cmpRes == 0) {
      memcpy(valueBuf, BTREE_VALUEPTR(tree, node, i), tree->md.valueSize);
      return 1;
    }
    if(cmpRes < 0) {
      return getFromChild(tree, node, i, key, valueBuf);
    }
  }
  return getFromChild(tree, node, i, key, valueBuf);
}

int BTreeGet(struct BTree *tree, void *key, void *valueBuf) {
#ifdef NIKOM_AMIGA
  return getFromNode(tree, tree->root, key, valueBuf);
#else
  uint8_t keyBe[4];
  uint8_t valBe[256];
  int ok;
  if(tree->md.keySize == (int)sizeof(int)) {
    NiKomPutBE32(keyBe, (uint32_t)(*(const int *)key));
    key = keyBe;
  }
  if(tree->md.valueSize <= (int)sizeof(valBe) &&
     (tree->md.valueSize % (int)sizeof(int)) == 0) {
    int k, n = tree->md.valueSize / (int)sizeof(int);
    int *dstInts = (int *)valueBuf;
    ok = getFromNode(tree, tree->root, key, valBe);
    if(ok) {
      for(k = 0; k < n; k++) {
        dstInts[k] = (int)(int32_t)NiKomGetBE32(valBe + k * 4);
      }
    }
    return ok;
  }
  return getFromNode(tree, tree->root, key, valueBuf);
#endif
}
