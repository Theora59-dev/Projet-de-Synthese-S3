#include "heap.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "aliases.h"
#include "dyntable.h"
#include "list.h"
#include "tree.h"
#include "util.h"

/**********************************************************************************
 * heap_node_t
 **********************************************************************************/

/**
 * Construire et initialiser un nouveau noeud d'un tas.
 *
 * @param[in] key
 * @param[in] data
 * @return le nouveau noeud créé
 */
static struct heap_node_t *new_heap_node(unsigned long key, void *data) {
	heap_node_t *node = calloc(1, sizeof(heap_node_t));

	assert(node);

	set_heap_node_data(node, data);
	set_heap_node_key(node, key);

	return node;
}

unsigned long get_heap_node_key(const struct heap_node_t *node) {
	assert(node);

	return node->key;
}

void *get_heap_node_data(const struct heap_node_t *node) {
	assert(node);

	return node->data;
}

unsigned int get_heap_node_dict_position(const struct heap_node_t *node) {
	assert(node);

	return node->dict_position;
}

void set_heap_node_key(struct heap_node_t *node, unsigned long newKey) {
	assert(node);

	node->key = newKey;
}

void set_heap_node_data(struct heap_node_t *node, void *newData) {
	assert(node);
	assert(newData);

	node->data = newData;
}

void set_heap_node_dict_position(struct heap_node_t *node,
                                 unsigned int newPosition) {
	assert(node);

	node->dict_position = newPosition;
}

// void view_heap_node(const struct heap_node_t * node, void (*viewData)(const
// void *)) {} void delete_heap_node(struct heap_node_t * node, void
// (*freeData)(void *)) {}

/**********************************************************************************
 * heap_t
 **********************************************************************************/

// type =
//    0 (Dynamic Table Heap)
//    1 (Complete Binary Tree Heap)
//    2 (Ordered List Heap)
struct heap_t *new_heap(int type) {
	struct heap_t *H = calloc(1, sizeof(struct heap_t));
	if (H == NULL) {
		ShowMessage("heap:new_heap : The memory is full", 1);
		return NULL;
	}
	H->dict = new_dyn_table();
	switch (type) {
	case 0:
		H->heap = new_dyn_table();
		H->heap_insert = dyn_table_heap_insert;
		H->heap_extract_min = dyn_table_heap_extract_min;
		H->heap_increase_priority = dyn_table_heap_increase_priority;
		H->heap_is_empty = dyn_table_heap_is_empty;
		H->view_heap = view_dyn_table_heap;
		H->delete_heap = delete_dyn_table_heap;
		break;
	case 1:
		H->heap = new_tree();
		H->heap_insert = tree_heap_insert;
		H->heap_extract_min = tree_heap_extract_min;
		H->heap_increase_priority = tree_heap_increase_priority;
		H->heap_is_empty = tree_heap_is_empty;
		H->view_heap = view_tree_heap;
		H->delete_heap = delete_tree_heap;
		break;
	case 2:
		H->heap = new_list();
		H->heap_insert = list_heap_insert;
		H->heap_extract_min = list_heap_extract_min;
		H->heap_increase_priority = list_heap_increase_priority;
		H->heap_is_empty = list_heap_is_empty;
		H->view_heap = view_list_heap;
		H->delete_heap = delete_list_heap;
		break;
	default:
		ShowMessage("heap:new_heap : Unknown heap type", 1);
		delete_dyn_table(H->dict, NULL);
		free(H);
		return NULL;
	}
	return H;
}

void *get_heap(const struct heap_t *H) {
	assert(H);
	return H->heap;
}

struct dyn_table_t *get_heap_dictionary(const struct heap_t *H) {
	assert(H);
	return H->dict;
}

/**********************************************************************************
 * ORDERED LIST HEAP
 **********************************************************************************/

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
unsigned int list_heap_insert(struct heap_t *H, unsigned long key, void *data) {
	assert(H);
	assert(data);

	// 1. Récupérer la liste contenue dans le tas
	list_t *L = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);

	// 2. Créer le nœud qui contient notre élément
	heap_node_t *newNode = new_heap_node(key, data);

	// 3. Réserver une position dans le dictionnaire
	unsigned int dict_position = get_dyn_table_used(dict);

	// Enregistrer cette position dans le nœud
	set_heap_node_dict_position(newNode, dict_position);

	// 4. Chercher où insérer le nouvel élément
	list_node_t *current = get_list_head(L);

	while (current != NULL) {
		heap_node_t *currentHeapNode = get_list_node_data(current);

		if (get_heap_node_key(currentHeapNode) > key) {
			break;
		}

		current = get_successor(current);
	}

	// 5. Insérer le nouvel élément à la bonne position
	list_node_t *insertedNode;

	if (current == get_list_head(L)) {
		// Liste vide ou insertion en tête
		list_insert_first(L, newNode);
		insertedNode = get_list_head(L);
	} else {
		// Insertion après le prédécesseur de current
		list_node_t *previous;

		if (current == NULL) {
			// On est arrivé à la fin de la liste
			previous = get_list_tail(L);
		} else {
			previous = get_predecessor(current);
		}

		list_insert_after(L, newNode, previous);
		insertedNode = get_successor(previous);
	}

	// 6. Ajouter le nœud de liste au dictionnaire
	dyn_table_insert(dict, insertedNode);

	// 7. Renvoyer la position dans le dictionnaire
	return dict_position;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
struct heap_node_t *list_heap_extract_min(struct heap_t *H) {
	assert(H);

	list_t *L = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);

	assert(L);
	assert(dict);

	assert(!list_is_empty(L));

	heap_node_t *node = get_list_node_data(get_list_head(L));

	dict->T[get_heap_node_dict_position(node)] = NULL;

	list_remove_first(L);

	return node;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
void list_heap_increase_priority(struct heap_t *H, unsigned int dict_position,
                                 unsigned long newKey) {
	assert(H);
	assert(H->heap_increase_priority);

	dyn_table_t *dict = get_heap_dictionary(H);
	list_node_t *cell = get_dyn_table_data(dict, dict_position);

	assert(cell);

	heap_node_t *node = get_list_node_data(cell);
	unsigned long oldKey = get_heap_node_key(node);
	set_heap_node_key(node, newKey);

	if (newKey < oldKey) {
		while (get_predecessor(cell) != NULL &&
		       get_heap_node_key(get_list_node_data(get_predecessor(cell))) >
		           newKey) {
			// swap
			list_node_t *previous = get_predecessor(cell);
			heap_node_t *a = get_list_node_data(cell);
			heap_node_t *b = get_list_node_data(previous);
			unsigned int a_dict_position = get_heap_node_dict_position(a);
			unsigned int b_dict_position = get_heap_node_dict_position(b);

			list_swap_nodes_data(cell, previous);
			set_dyn_table_data(dict, a_dict_position, previous);
			set_dyn_table_data(dict, b_dict_position, cell);
			cell = previous;
		}
	} else if (newKey > oldKey) {
		while (get_successor(cell) != NULL &&
		       get_heap_node_key(get_list_node_data(get_successor(cell))) <
		           newKey) {
			// swap
			list_node_t *next = get_successor(cell);
			heap_node_t *a = get_list_node_data(cell);
			heap_node_t *b = get_list_node_data(next);
			unsigned int a_dict_position = get_heap_node_dict_position(a);
			unsigned int b_dict_position = get_heap_node_dict_position(b);

			list_swap_nodes_data(cell, next);
			set_dyn_table_data(dict, a_dict_position, next);
			set_dyn_table_data(dict, b_dict_position, cell);
			cell = next;
		}
	}
}

int list_heap_is_empty(const void *H) {
	assert(H);

	return list_is_empty((list_t *)get_heap((heap_t *)H));
}

void view_list_heap(const struct heap_t *H,
                    void (*viewHeapNode)(const void *)) {
	view_list(get_heap(H), viewHeapNode);
}

void delete_list_heap(struct heap_t *H, void (*freeHeapNode)(void *)) {
	delete_list(get_heap(H), freeHeapNode);

	delete_dyn_table(get_heap_dictionary(H), NULL);
}

/**********************************************************************************
 * DYNAMIC TABLE HEAP
 **********************************************************************************/

/**
 * Corrige la position de l'élément à la position \p position du tas \p H
 * en le comparant avec son père ((position -1) / 2) et en l'échangeant avec lui
 * si nécessaire. Le dictionnaire est mis à jour en même temps.
 *
 * Procédure récursive.
 *
 * @param[in] H
 * @param[in] position
 */
static void dyn_table_heap_update_upwards(struct heap_t *H,
                                          unsigned int position) {
	dyn_table_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);

	if (position == 0) {
		return;
	}

	unsigned int parent = (position - 1) / 2;
	heap_node_t *current = get_dyn_table_data(T, position);
	heap_node_t *father = get_dyn_table_data(T, parent);

	if (get_heap_node_key(current) >= get_heap_node_key(father)) {
		return;
	}

	dyn_table_swap_nodes_data(T, position, parent);
	*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(current)) =
	    (int)parent;
	*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(father)) =
	    (int)position;

	dyn_table_heap_update_upwards(H, parent);
}

/**
 * Corrige la position de l'élément à la position \p position en le comparant
 * avec ses fils (2*position+1, 2*position+2) et en l'échangeant avec le fils de
 * la plus grande priorité si nécessaire. Le dictionnaire est mis à jour en même
 * temps.
 *
 * Procédure récursive.
 *
 * @param[in] H
 * @param[in] position
 */
static void dyn_table_heap_update_downwards(struct heap_t *H,
                                            unsigned int position) {
	dyn_table_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	unsigned int used = get_dyn_table_used(T);
	unsigned int left = 2 * position + 1;
	unsigned int right = left + 1;
	unsigned int smallest = position;

	if (left < used &&
	    get_heap_node_key(get_dyn_table_data(T, left)) <
	        get_heap_node_key(get_dyn_table_data(T, smallest))) {
		smallest = left;
	}
	if (right < used &&
	    get_heap_node_key(get_dyn_table_data(T, right)) <
	        get_heap_node_key(get_dyn_table_data(T, smallest))) {
		smallest = right;
	}

	if (smallest == position) {
		return;
	}

	heap_node_t *current = get_dyn_table_data(T, position);
	heap_node_t *child = get_dyn_table_data(T, smallest);
	dyn_table_swap_nodes_data(T, position, smallest);
	*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(current)) =
	    (int)smallest;
	*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(child)) =
	    (int)position;

	dyn_table_heap_update_downwards(H, smallest);
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
unsigned int dyn_table_heap_insert(struct heap_t *H, unsigned long key,
                                   void *data) {
	assert(H);
	assert(data);

	dyn_table_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	unsigned int dict_position = get_dyn_table_used(dict);

	heap_node_t *node = new_heap_node(key, data);
	set_heap_node_dict_position(node, dict_position);

	unsigned int position = get_dyn_table_used(T);
	int *slot = malloc(sizeof(int));
	assert(slot);
	*slot = (int)position;
	dyn_table_insert(dict, slot);
	dyn_table_insert(T, node);

	dyn_table_heap_update_upwards(H, position);

	return dict_position;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
struct heap_node_t *dyn_table_heap_extract_min(struct heap_t *H) {
	assert(H);

	dyn_table_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	assert(!dyn_table_is_empty(T));

	heap_node_t *min = get_dyn_table_data(T, 0);
	unsigned int min_dict_position = get_heap_node_dict_position(min);
	heap_node_t *last = dyn_table_remove(T);

	if (get_dyn_table_used(T) > 0) {
		set_dyn_table_data(T, 0, last);
		*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(last)) =
		    0;
		dyn_table_heap_update_downwards(H, 0);
	}

	free(get_dyn_table_data(dict, min_dict_position));
	dict->T[min_dict_position] = NULL;

	return min;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
void dyn_table_heap_increase_priority(struct heap_t *H,
                                      unsigned int dict_position,
                                      unsigned long newKey) {
	assert(H);

	dyn_table_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	int *slot = get_dyn_table_data(dict, dict_position);
	assert(slot);
	unsigned int position = (unsigned int)*slot;
	heap_node_t *node = get_dyn_table_data(T, position);
	unsigned long oldKey = get_heap_node_key(node);
	set_heap_node_key(node, newKey);

	if (newKey < oldKey) {
		dyn_table_heap_update_upwards(H, position);
	} else if (newKey > oldKey) {
		dyn_table_heap_update_downwards(H, position);
	}
}

int dyn_table_heap_is_empty(const void *H) {
	return dyn_table_is_empty((dyn_table_t *)get_heap((heap_t *)H));
}

void view_dyn_table_heap(const struct heap_t *H,
                         void (*viewHeapNode)(const void *)) {
	assert(viewHeapNode);

	view_dyn_table(get_heap(H), viewHeapNode);
}

void delete_dyn_table_heap(struct heap_t *H, void (*freeHeapNode)(void *)) {
	delete_dyn_table(get_heap(H), freeHeapNode);
	delete_dyn_table(get_heap_dictionary(H), free);
}

/**********************************************************************************
 * COMPLETE BINARY TREE HEAP
 **********************************************************************************/

/**
 * Corrige la position du nœud à la position \p position
 * de l'arbre raciné à \p node en le comparant avec son père
 * et en l'échangeant avec lui si nécessaire.
 * Le dictionnaire est mis à jour en même temps.
 *
 * Procédure récursive. En descendant, on cherche le premier nœud
 * à corriger qui se trouve dans la position \p position (de la même façon
 * que dans insert_into_subtree). En remontant, on corrige en échangeant
 * avec le père, si besoin.
 *
 * Procédure difficile !
 *
 * @param[in] H
 * @param[in] position
 * @param[in] node
 */
static void tree_heap_update_upwards(struct heap_t *H, unsigned int position,
                                     struct tree_node_t *node) {
	dyn_table_t *dict = get_heap_dictionary(H);

	if (position == 0) {
		return;
	}

	unsigned int parent_position = (position - 1) / 2;
	tree_node_t *parent = tree_find_node(get_heap(H), parent_position);
	heap_node_t *current = get_tree_node_data(node);
	heap_node_t *father = get_tree_node_data(parent);
	unsigned int current_dict_position = get_heap_node_dict_position(current);
	unsigned int father_dict_position = get_heap_node_dict_position(father);
	unsigned int current_position = (unsigned int)*(
	    (int *)get_dyn_table_data(dict, current_dict_position));
	unsigned int father_position = (unsigned int)*(
	    (int *)get_dyn_table_data(dict, father_dict_position));

	if (get_heap_node_key(current) >= get_heap_node_key(father)) {
		return;
	}

	tree_swap_nodes_data(node, parent);
	*(int *)get_dyn_table_data(dict, current_dict_position) =
	    (int)father_position;
	*(int *)get_dyn_table_data(dict, father_dict_position) =
	    (int)current_position;

	tree_heap_update_upwards(H, parent_position, parent);
}

/**
 * Corrige la position du nœud \p node en le comparant avec ses fils
 * et en l'échangeant avec le fils de la plus grande priorité si nécessaire.
 * Le dictionnaire est mis à jour en même temps.
 *
 * Procédure récursive.
 *
 * NB: Le sous-arbre avec racine \p node ne peut pas être vide.
 *
 * @param[in] H
 * @param[in] node
 */
static void tree_heap_update_downwards(struct heap_t *H,
                                       struct tree_node_t *node) {
	dyn_table_t *dict = get_heap_dictionary(H);

	tree_node_t *best = NULL;
	unsigned long bestKey = get_heap_node_key(get_tree_node_data(node));
	tree_node_t *left = get_left(node);
	tree_node_t *right = get_right(node);

	if (left != NULL &&
	    get_heap_node_key(get_tree_node_data(left)) < bestKey) {
		best = left;
		bestKey = get_heap_node_key(get_tree_node_data(left));
	}
	if (right != NULL &&
	    get_heap_node_key(get_tree_node_data(right)) < bestKey) {
		best = right;
	}

	if (best == NULL) {
		return;
	}

	heap_node_t *current = get_tree_node_data(node);
	heap_node_t *child = get_tree_node_data(best);
	unsigned int current_dict_position = get_heap_node_dict_position(current);
	unsigned int child_dict_position = get_heap_node_dict_position(child);
	unsigned int current_position = (unsigned int)*(
	    (int *)get_dyn_table_data(dict, current_dict_position));
	unsigned int child_position = (unsigned int)*(
	    (int *)get_dyn_table_data(dict, child_dict_position));

	tree_swap_nodes_data(node, best);
	*(int *)get_dyn_table_data(dict, current_dict_position) =
	    (int)child_position;
	*(int *)get_dyn_table_data(dict, child_dict_position) =
	    (int)current_position;

	tree_heap_update_downwards(H, best);
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
unsigned int tree_heap_insert(struct heap_t *H, unsigned long key, void *data) {
	assert(H);
	assert(data);

	tree_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	unsigned int dict_position = get_dyn_table_used(dict);

	heap_node_t *node = new_heap_node(key, data);
	set_heap_node_dict_position(node, dict_position);

	unsigned int position = get_tree_size(T);
	int *slot = malloc(sizeof(int));
	assert(slot);
	*slot = (int)position;
	dyn_table_insert(dict, slot);
	tree_insert(T, node);

	tree_heap_update_upwards(H, position, tree_find_node(T, position));

	return dict_position;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
struct heap_node_t *tree_heap_extract_min(struct heap_t *H) {
	assert(H);

	tree_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	assert(!tree_is_empty(T));

	tree_node_t *root = tree_find_node(T, 0);
	heap_node_t *min = get_tree_node_data(root);
	unsigned int min_dict_position = get_heap_node_dict_position(min);
	heap_node_t *last = tree_remove(T);

	if (!tree_is_empty(T)) {
		set_tree_node_data(root, last);
		*(int *)get_dyn_table_data(dict, get_heap_node_dict_position(last)) =
		    0;
		tree_heap_update_downwards(H, root);
	}

	free(get_dyn_table_data(dict, min_dict_position));
	dict->T[min_dict_position] = NULL;

	return min;
}

// N'oubliez pas à mettre à jour le dictionnaire, si besoin !
void tree_heap_increase_priority(struct heap_t *H, unsigned int dict_position,
                                 unsigned long newKey) {
	assert(H);

	tree_t *T = get_heap(H);
	dyn_table_t *dict = get_heap_dictionary(H);
	int *slot = get_dyn_table_data(dict, dict_position);
	assert(slot);
	unsigned int position = (unsigned int)*slot;
	tree_node_t *node = tree_find_node(T, position);
	heap_node_t *payload = get_tree_node_data(node);
	unsigned long oldKey = get_heap_node_key(payload);
	set_heap_node_key(payload, newKey);

	if (newKey < oldKey) {
		tree_heap_update_upwards(H, position, node);
	} else if (newKey > oldKey) {
		tree_heap_update_downwards(H, node);
	}
}

int tree_heap_is_empty(const void *H) {
	return tree_is_empty((tree_t *)get_heap((heap_t *)H));
}

void view_tree_heap(const struct heap_t *H,
                    void (*viewHeapNode)(const void *)) {
	assert(viewHeapNode);

	view_tree(get_heap(H), viewHeapNode, 0);
}

void delete_tree_heap(struct heap_t *H, void (*freeHeapNode)(void *)) {
	delete_tree(get_heap(H), freeHeapNode);
	delete_dyn_table(get_heap_dictionary(H), free);
}
