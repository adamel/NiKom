#include "NiKomList.h"

#ifndef NIKOM_AMIGA

void NewList(struct List *list) {
  list->lh_Head = (struct Node *)&list->lh_Tail;
  list->lh_Tail = NULL;
  list->lh_TailPred = (struct Node *)&list->lh_Head;
}

void AddHead(struct List *list, struct Node *node) {
  struct Node *succ = list->lh_Head;
  node->ln_Succ = succ;
  node->ln_Pred = (struct Node *)&list->lh_Head;
  succ->ln_Pred = node;
  list->lh_Head = node;
}

void AddTail(struct List *list, struct Node *node) {
  struct Node *pred = list->lh_TailPred;
  node->ln_Succ = (struct Node *)&list->lh_Tail;
  node->ln_Pred = pred;
  pred->ln_Succ = node;
  list->lh_TailPred = node;
}

struct Node *RemHead(struct List *list) {
  struct Node *node = list->lh_Head;
  if(node->ln_Succ == NULL) {
    return NULL;
  }
  list->lh_Head = node->ln_Succ;
  node->ln_Succ->ln_Pred = (struct Node *)&list->lh_Head;
  return node;
}

struct Node *RemTail(struct List *list) {
  struct Node *node = list->lh_TailPred;
  if(node->ln_Pred == NULL) {
    return NULL;
  }
  list->lh_TailPred = node->ln_Pred;
  node->ln_Pred->ln_Succ = (struct Node *)&list->lh_Tail;
  return node;
}

void Remove(struct Node *node) {
  node->ln_Pred->ln_Succ = node->ln_Succ;
  node->ln_Succ->ln_Pred = node->ln_Pred;
}

void Insert(struct List *list, struct Node *node, struct Node *listNode) {
  if(listNode == NULL) {
    AddHead(list, node);
  } else if(listNode->ln_Succ == NULL) {
    AddTail(list, node);
  } else {
    struct Node *succ = listNode->ln_Succ;
    node->ln_Succ = succ;
    node->ln_Pred = listNode;
    listNode->ln_Succ = node;
    succ->ln_Pred = node;
  }
}

#endif /* !NIKOM_AMIGA */
