#ifndef NIKOMLIST_H
#define NIKOMLIST_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <exec/lists.h>
#include <exec/nodes.h>
#include <proto/exec.h>
#ifdef HAVE_PROTO_ALIB_H
# include <proto/alib.h>
#endif

#else /* !NIKOM_AMIGA */

#include <stddef.h>

struct MinNode {
  struct MinNode *mln_Succ;
  struct MinNode *mln_Pred;
};

struct MinList {
  struct MinNode *mlh_Head;
  struct MinNode *mlh_Tail;
  struct MinNode *mlh_TailPred;
};

struct Node {
  struct Node *ln_Succ;
  struct Node *ln_Pred;
  uint8_t ln_Type;
  int8_t ln_Pri;
  char *ln_Name;
};

struct List {
  struct Node *lh_Head;
  struct Node *lh_Tail;
  struct Node *lh_TailPred;
  uint8_t lh_Type;
  uint8_t l_pad;
};

#define IsListEmpty(x) \
  (((struct List *)(x))->lh_TailPred == (struct Node *)(x))

void NewList(struct List *list);
void AddHead(struct List *list, struct Node *node);
void AddTail(struct List *list, struct Node *node);
struct Node *RemHead(struct List *list);
struct Node *RemTail(struct List *list);
void Remove(struct Node *node);
void Insert(struct List *list, struct Node *node, struct Node *listNode);

#endif /* NIKOM_AMIGA */

#endif /* NIKOMLIST_H */
