#include "test_utils.h"

#include <stdio.h>
#include <stdlib.h>

#include "aliases.h"
#include "dyntable.h"
#include "heap.h"
#include "list.h"
#include "tree.h"
#include "util.h"

/*
 * Tests du tas-min générique (include/heap.h, src/heap.c).
 *
 * Les trois implémentations sont testées de la même façon :
 *   type 0 : tableau dynamique,
 *   type 1 : arbre binaire complet,
 *   type 2 : liste ordonnée.
 *
 * On vérifie à la fois le comportement observable (extractions triées,
 * dictionnaire, vacuité, affichage, libération) et la cohérence interne
 * (propriété de tas + dictionnaire qui pointe sur les bonnes cases).
 */

static const char *heap_type_name(int type) {
	switch (type) {
	case 0:
		return "tableau dynamique";
	case 1:
		return "arbre binaire complet";
	case 2:
		return "liste ordonnée";
	default:
		return "inconnu";
	}
}

static int freed_count = 0;

/* Libère la donnée puis le nœud du tas, et compte les nœuds libérés. */
static void counting_free_heap_node(void *data) {
	heap_node_t *node = (heap_node_t *)data;
	if (node == NULL) {
		return;
	}
	free(node->data);
	free(node);
	freed_count++;
}

/* Affichage minimal d'un nœud de tas, utilisé pour tester view_*_heap. */
static void view_heap_node_key(const void *data) {
	const heap_node_t *node = (const heap_node_t *)data;
	printf("%lu;", get_heap_node_key(node));
}

static heap_t *make_heap(int type) {
	heap_t *H = new_heap(type);

	TEST_ASSERT(H != NULL);
	if (H == NULL) {
		fprintf(stderr, "Impossible de créer le tas de type %d (%s)\n", type,
		        heap_type_name(type));
		exit(EXIT_FAILURE);
	}

	return H;
}

/* Insère une donnée entière et renvoie la position au dictionnaire. */
static unsigned int insert_int(heap_t *H, unsigned long key, int value) {
	return H->heap_insert(H, key, test_new_int(value));
}

static void free_extracted_node(heap_node_t *node) {
	if (node == NULL) {
		return;
	}
	freeInt(get_heap_node_data(node));
	free(node);
}

static void check_extracted_node(heap_node_t *node, unsigned long expected_key,
                                 int expected_data) {
	TEST_ASSERT(node != NULL);
	if (node == NULL) {
		return;
	}
	TEST_ASSERT_EQ_INT(expected_key, get_heap_node_key(node));
	TEST_ASSERT_EQ_INT(expected_data, *(int *)get_heap_node_data(node));
}

/*
 * Vérifie que le dictionnaire pointe bien, pour chaque nœud du tas, vers la
 * position réelle de ce nœud, et que la propriété de tas-min est respectée.
 */
static void check_heap_consistency(heap_t *H) {
	dyn_table_t *dict = get_heap_dictionary(H);
	unsigned int dict_used = get_dyn_table_used(dict);

	TEST_ASSERT(H != NULL && dict != NULL);

	unsigned int live_nodes = 0;
	for (unsigned int i = 0; i < dict_used; i++) {
		if (get_dyn_table_data(dict, i) != NULL) {
			live_nodes++;
		}
	}

	switch (H->heap_insert == dyn_table_heap_insert   ? 0
	        : H->heap_insert == tree_heap_insert      ? 1
	        : H->heap_insert == list_heap_insert      ? 2
	                                                  : -1) {
	case 0: {
		dyn_table_t *T = get_heap(H);
		unsigned int used = get_dyn_table_used(T);
		TEST_ASSERT_EQ_INT(used, live_nodes);

		for (unsigned int i = 0; i < used; i++) {
			heap_node_t *node = get_dyn_table_data(T, i);
			int *slot = get_dyn_table_data(dict,
			                               get_heap_node_dict_position(node));
			TEST_ASSERT(slot != NULL);
			if (slot != NULL) {
				TEST_ASSERT_EQ_INT(i, (unsigned int)*slot);
			}

			if (i > 0) {
				unsigned int parent = (i - 1) / 2;
				heap_node_t *father = get_dyn_table_data(T, parent);
				TEST_ASSERT(get_heap_node_key(father) <=
				            get_heap_node_key(node));
			}
		}
		break;
	}
	case 1: {
		tree_t *T = get_heap(H);
		unsigned int size = get_tree_size(T);
		TEST_ASSERT_EQ_INT(size, live_nodes);

		for (unsigned int i = 0; i < size; i++) {
			tree_node_t *tree_node = tree_find_node(T, i);
			TEST_ASSERT(tree_node != NULL);
			if (tree_node == NULL) {
				continue;
			}

			heap_node_t *node = get_tree_node_data(tree_node);
			int *slot = get_dyn_table_data(dict,
			                               get_heap_node_dict_position(node));
			TEST_ASSERT(slot != NULL);
			if (slot != NULL) {
				TEST_ASSERT_EQ_INT(i, (unsigned int)*slot);
			}

			if (i > 0) {
				unsigned int parent = (i - 1) / 2;
				tree_node_t *father_node = tree_find_node(T, parent);
				heap_node_t *father = get_tree_node_data(father_node);
				TEST_ASSERT(get_heap_node_key(father) <=
				            get_heap_node_key(node));
			}
		}
		break;
	}
	case 2: {
		list_t *L = get_heap(H);
		unsigned int size = get_list_size(L);
		TEST_ASSERT_EQ_INT(size, live_nodes);

		list_node_t *current = get_list_head(L);
		unsigned long previous_key = 0;
		int first = 1;
		while (current != NULL) {
			heap_node_t *node = get_list_node_data(current);
			list_node_t *slot = get_dyn_table_data(
			    dict, get_heap_node_dict_position(node));
			TEST_ASSERT_EQ_PTR(current, slot);

			if (!first) {
				TEST_ASSERT(previous_key <= get_heap_node_key(node));
			}
			previous_key = get_heap_node_key(node);
			first = 0;

			current = get_successor(current);
		}
		break;
	}
	default:
		fprintf(stderr, "Type de tas non reconnu dans check_heap_consistency\n");
		TEST_ASSERT(0);
		break;
	}
}

/* -------------------------------------------------------------------------- */
/* Nœuds                                                                      */
/* -------------------------------------------------------------------------- */

static void test_heap_node_accessors(void) {
	heap_node_t *node = calloc(1, sizeof(*node));
	TEST_ASSERT(node != NULL);
	if (node == NULL) {
		return;
	}

	int *value = test_new_int(42);
	int *other = test_new_int(7);

	set_heap_node_key(node, 10);
	set_heap_node_data(node, value);
	set_heap_node_dict_position(node, 3);

	TEST_ASSERT_EQ_INT(10, get_heap_node_key(node));
	TEST_ASSERT_EQ_PTR(value, get_heap_node_data(node));
	TEST_ASSERT_EQ_INT(3, get_heap_node_dict_position(node));

	set_heap_node_key(node, 20);
	set_heap_node_data(node, other);
	set_heap_node_dict_position(node, 5);

	TEST_ASSERT_EQ_INT(20, get_heap_node_key(node));
	TEST_ASSERT_EQ_PTR(other, get_heap_node_data(node));
	TEST_ASSERT_EQ_INT(5, get_heap_node_dict_position(node));

	freeInt(value);
	freeInt(other);
	free(node);
}

/* -------------------------------------------------------------------------- */
/* Construction                                                               */
/* -------------------------------------------------------------------------- */

static void test_new_heap(int type) {
	heap_t *H = make_heap(type);

	TEST_ASSERT(get_heap(H) != NULL);
	TEST_ASSERT(get_heap_dictionary(H) != NULL);
	TEST_ASSERT(H->heap_insert != NULL);
	TEST_ASSERT(H->heap_extract_min != NULL);
	TEST_ASSERT(H->heap_increase_priority != NULL);
	TEST_ASSERT(H->heap_is_empty != NULL);
	TEST_ASSERT(H->view_heap != NULL);
	TEST_ASSERT(H->delete_heap != NULL);
	TEST_ASSERT(H->heap_is_empty(H));
	TEST_ASSERT_EQ_INT(0, get_dyn_table_used(get_heap_dictionary(H)));

	/* Vérifie que le type choisi est bien celui attendu. */
	switch (type) {
	case 0:
		TEST_ASSERT(H->heap_insert == dyn_table_heap_insert);
		TEST_ASSERT(H->heap_extract_min == dyn_table_heap_extract_min);
		TEST_ASSERT(H->heap_increase_priority ==
		            dyn_table_heap_increase_priority);
		TEST_ASSERT(H->heap_is_empty == dyn_table_heap_is_empty);
		TEST_ASSERT(H->view_heap == view_dyn_table_heap);
		TEST_ASSERT(H->delete_heap == delete_dyn_table_heap);
		break;
	case 1:
		TEST_ASSERT(H->heap_insert == tree_heap_insert);
		TEST_ASSERT(H->heap_extract_min == tree_heap_extract_min);
		TEST_ASSERT(H->heap_increase_priority ==
		            tree_heap_increase_priority);
		TEST_ASSERT(H->heap_is_empty == tree_heap_is_empty);
		TEST_ASSERT(H->view_heap == view_tree_heap);
		TEST_ASSERT(H->delete_heap == delete_tree_heap);
		break;
	case 2:
		TEST_ASSERT(H->heap_insert == list_heap_insert);
		TEST_ASSERT(H->heap_extract_min == list_heap_extract_min);
		TEST_ASSERT(H->heap_increase_priority ==
		            list_heap_increase_priority);
		TEST_ASSERT(H->heap_is_empty == list_heap_is_empty);
		TEST_ASSERT(H->view_heap == view_list_heap);
		TEST_ASSERT(H->delete_heap == delete_list_heap);
		break;
	}

	check_heap_consistency(H);

	H->delete_heap(H, counting_free_heap_node);
	free(H);
}

/* -------------------------------------------------------------------------- */
/* Insertion / extraction                                                     */
/* -------------------------------------------------------------------------- */

static void test_insert_extract(int type) {
	heap_t *H = make_heap(type);

	/* Ordre volontairement mélangé, avec quelques clés déjà présentes. */
	unsigned long keys[] = {5, 3, 8, 1, 4, 9, 0, 7, 2, 6};
	unsigned int count = (unsigned int)(sizeof(keys) / sizeof(keys[0]));

	for (unsigned int i = 0; i < count; i++) {
		insert_int(H, keys[i], (int)keys[i] * 10);
		TEST_ASSERT(!H->heap_is_empty(H));
		check_heap_consistency(H);
	}

	TEST_ASSERT(!H->heap_is_empty(H));

	for (unsigned int i = 0; i < count; i++) {
		heap_node_t *node = H->heap_extract_min(H);

		check_extracted_node(node, i, (int)i * 10);
		if (node != NULL) {
			/* Le dictionnaire ne doit plus référencer ce nœud extrait. */
			TEST_ASSERT_EQ_PTR(
			    NULL, get_dyn_table_data(get_heap_dictionary(H),
			                             get_heap_node_dict_position(node)));
		}
		free_extracted_node(node);

		if (i + 1 < count) {
			TEST_ASSERT(!H->heap_is_empty(H));
			check_heap_consistency(H);
		}
	}

	TEST_ASSERT(H->heap_is_empty(H));
	check_heap_consistency(H);

	H->delete_heap(H, counting_free_heap_node);
	free(H);
}

static void test_extract_until_empty(int type) {
	heap_t *H = make_heap(type);

	insert_int(H, 2, 20);
	insert_int(H, 1, 10);
	insert_int(H, 3, 30);

	heap_node_t *node = H->heap_extract_min(H);
	check_extracted_node(node, 1, 10);
	free_extracted_node(node);

	node = H->heap_extract_min(H);
	check_extracted_node(node, 2, 20);
	free_extracted_node(node);

	node = H->heap_extract_min(H);
	check_extracted_node(node, 3, 30);
	free_extracted_node(node);

	TEST_ASSERT(H->heap_is_empty(H));
	check_heap_consistency(H);

	/* Vider puis réutiliser le tas doit fonctionner. */
	insert_int(H, 4, 40);
	TEST_ASSERT(!H->heap_is_empty(H));
	check_heap_consistency(H);

	node = H->heap_extract_min(H);
	check_extracted_node(node, 4, 40);
	free_extracted_node(node);
	TEST_ASSERT(H->heap_is_empty(H));

	H->delete_heap(H, counting_free_heap_node);
	free(H);
}

/* -------------------------------------------------------------------------- */
/* Augmentation / diminution de priorité                                      */
/* -------------------------------------------------------------------------- */

static void test_increase_priority(int type) {
	heap_t *H = make_heap(type);

	/* positions[i] est la position au dictionnaire du nœud de clé keys[i]. */
	unsigned long keys[] = {5, 3, 8, 1, 4};
	unsigned int count = (unsigned int)(sizeof(keys) / sizeof(keys[0]));
	unsigned int positions[5];

	for (unsigned int i = 0; i < count; i++) {
		positions[i] = insert_int(H, keys[i], (int)keys[i] * 10);
	}
	check_heap_consistency(H);

	/* Augmenter la priorité = diminuer la clé (8 -> 0). */
	H->heap_increase_priority(H, positions[2], 0);
	check_heap_consistency(H);

	/* Diminuer la priorité = augmenter la clé (1 -> 6). */
	H->heap_increase_priority(H, positions[3], 6);
	check_heap_consistency(H);

	/* Nouvelle clé identique : le tas ne doit pas être modifié. */
	H->heap_increase_priority(H, positions[0], 5);
	check_heap_consistency(H);

	/* Extraction attendue : 0(80), 3(30), 4(40), 5(50), 6(10). */
	struct {
		unsigned long key;
		int data;
	} expected[] = {{0, 80}, {3, 30}, {4, 40}, {5, 50}, {6, 10}};
	unsigned int expected_count =
	    (unsigned int)(sizeof(expected) / sizeof(expected[0]));

	for (unsigned int i = 0; i < expected_count; i++) {
		heap_node_t *node = H->heap_extract_min(H);
		check_extracted_node(node, expected[i].key, expected[i].data);
		free_extracted_node(node);

		if (i + 1 < expected_count) {
			check_heap_consistency(H);
		}
	}

	TEST_ASSERT(H->heap_is_empty(H));
	H->delete_heap(H, counting_free_heap_node);
	free(H);
}

/* -------------------------------------------------------------------------- */
/* Affichage                                                                  */
/* -------------------------------------------------------------------------- */

static void test_view_heap(int type) {
	heap_t *H = make_heap(type);

	insert_int(H, 3, 30);
	insert_int(H, 1, 10);
	insert_int(H, 2, 20);
	check_heap_consistency(H);

	test_capture_t capture = test_capture_begin();
	H->view_heap(H, view_heap_node_key);
	char *output = test_capture_end(&capture);

	TEST_ASSERT(output != NULL);
	if (output != NULL) {
		if (type == 0) {
			TEST_ASSERT(strstr(output, "Début DynTable") != NULL);
			TEST_ASSERT(strstr(output, "Fin DynTable") != NULL);
		} else if (type == 2) {
			TEST_ASSERT(strstr(output, "Liste de taille") != NULL);
			TEST_ASSERT(strstr(output, "Fin de la liste") != NULL);
		}
		TEST_ASSERT(strstr(output, "1;") != NULL);
		TEST_ASSERT(strstr(output, "2;") != NULL);
		TEST_ASSERT(strstr(output, "3;") != NULL);
	}
	free(output);

	H->delete_heap(H, counting_free_heap_node);
	free(H);
}

/* -------------------------------------------------------------------------- */
/* Vacuité et libération                                                      */
/* -------------------------------------------------------------------------- */

static void test_delete_heap(int type) {
	heap_t *H = make_heap(type);

	for (int i = 0; i < 4; i++) {
		insert_int(H, (unsigned long)i, i);
	}
	check_heap_consistency(H);

	freed_count = 0;
	H->delete_heap(H, counting_free_heap_node);
	TEST_ASSERT_EQ_INT(4, freed_count);
	free(H);

	/* Suppression d'un tas vide : aucun nœud à libérer. */
	H = make_heap(type);
	freed_count = 0;
	H->delete_heap(H, counting_free_heap_node);
	TEST_ASSERT_EQ_INT(0, freed_count);
	free(H);

}

int main(void) {
	printf("=== Tests de heap.h ===\n");

	test_heap_node_accessors();

	for (int type = 0; type <= 2; type++) {
		printf("--- Tas %d : %s ---\n", type, heap_type_name(type));
		test_new_heap(type);
		test_insert_extract(type);
		test_extract_until_empty(type);
		test_increase_priority(type);
		test_view_heap(type);
		test_delete_heap(type);
	}

	return test_summary("heap");
}
