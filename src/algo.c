#include "algo.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aliases.h"

#include "dyntable.h"
#include "graph.h"
#include "heap.h"
#include "list.h"
#include "util.h"

#define INFINITY ULONG_MAX

static void view_dijkstra_heap_node(const void *node) {
	assert(node);
	struct heap_node_t *heap_node = (struct heap_node_t *)node;
	printf("(%lu, %s)", get_heap_node_key(heap_node),
	       get_vertex_id(get_heap_node_data(heap_node)));
}

/*
 * 1: // Initialisation
 * 2: pour chaque sommet v ∈ V , v̸ = s faire
 * 3:       dist(v) ← ∞
 *          pred(v) ← ⊘
 * 4: dist(s) ← 0
 *    pred(s) ← ⊘
 * 5: A ← V // ensemble de sommets non trait´es
 * 6:
 * 7: tant que A̸ = ∅ faire
 * 8:   Soit v ∈ A le sommet avec dist(v) = min{dist(u)|u ∈ A}
 * 9:   A ← A \ {v}
 * 10:  pour tout voisin u de v faire
 * 11:      si dist(u) > dist(v) + w(u, v) alors
 * 12:          dist(u) ← dist(v) + w(u, v)
 * 13:          pred(u) ← v
 */
void Dijkstra(graph G, const char *source_name, int heap_type) {
	vertex_t *source_node = NULL;

	// Recherche du sommet de départ : on parcourt le tableau jusqu'à
	// trouver source_name.
	for (uint i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *v = get_dyn_table_data(G, i);
		if (strcmp(get_vertex_id(v), source_name) == 0) {
			source_node = v;
			break;
		}
	}
	assert(source_node);

	/* Lignes 1 à 5 de l'algorithme : A = V. Le tas est la file de
	 * priorité qui contient tous les sommets non encore traités ; sa
	 * clé est la distance actuelle au départ. */
	heap_t *H = new_heap(heap_type);

	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *v = get_dyn_table_data(G, i);

		/* Lignes 2 à 4 : dist(v) = INFINITY pour tous les sommets,
		 * sauf dist(s) = 0 pour le sommet source. */
		unsigned long d = INFINITY;
		if (v == source_node) {
			d = 0;
		}

		set_vertex_total_distance(v, d);
		set_vertex_predecessor(v, NULL); /* pred(v) = ⊘ */

		/* La position renvoyée par l'insertion est mémorisée dans le
		 * sommet : elle servira à modifier sa priorité (ligne 12). */
		uint pos = list_heap_insert(H, d, v);
		set_vertex_dict_position(v, pos);
	}

	/* Ligne 7 : tant que A n'est pas vide, donc tant que le tas
	 * contient des sommets. */
	while (!H->heap_is_empty(H)) {
		/* Ligne 8 : on extrait le sommet v de distance minimale,
		 * c'est-à-dire celui qui a la plus petite clé du tas-min. */
		heap_node_t *m = H->heap_extract_min(H);
		vertex_t *v = get_heap_node_data(m);
		unsigned long dv = get_heap_node_key(m);

		/* extract_min alloue un nouveau nœud de tas : on libère ce
		 * nœud, mais pas v qui appartient au graphe. */
		free(m);

		/* Ligne 9 : A = A \ {v}. UINT_MAX marque les sommets déjà
		 * traités (même convention que reset_graph). */
		set_vertex_dict_position(v, UINT_MAX);

		/* Ligne 10 : parcours de toutes les arêtes incidentes à v. */
		list_t *inc = get_vertex_incidence_list(v);
		list_node_t *n = get_list_head(inc);
		while (n != NULL) {
			edge_t *e = get_list_node_data(n);

			// Le graphe est non orienté : l'arête figure dans les deux
			// listes d'incidence. On récupère donc l'autre extrémité.
			vertex_t *u = get_edge_endpoint_U(e);
			if (u == v) {
				u = get_edge_endpoint_V(e);
			}

			/* Un sommet déjà traité ne doit plus être détendu. */
			if (get_vertex_dict_position(u) != UINT_MAX) {
				unsigned int w = get_edge_distance(e);

				/* Ligne 11 : dist(u) > dist(v) + w. La garde évite le
				 * débordement, INFINITY valant ULONG_MAX. */
				if (dv <= INFINITY - w) {
					unsigned long candidate = dv + w;
					if (get_vertex_total_distance(u) > candidate) {
						/* Lignes 12 et 13 : mise à jour de la
						 * distance et du prédécesseur. */
						set_vertex_total_distance(u, candidate);
						set_vertex_predecessor(u, v);

						/* La clé suit la nouvelle distance : plus
						 * petite clé = plus grande priorité. */
						H->heap_increase_priority(
						    H, get_vertex_dict_position(u), candidate);
					}
				}
			}
			n = get_successor(n);
		}
	}

	// Supprimer le tas (devenu inutile)
	H->delete_heap(H, free);
	free(H);
}

void view_solution(graph G, const char *source_name) {
	assert(G);

	printf("%u\n", get_dyn_table_used(G));
	printf("%s\n", source_name);

	// On parcours tout le graph
	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *v = get_dyn_table_data(G, i);
		unsigned long d = get_vertex_total_distance(v);

		printf("%s ", get_vertex_id(v));
		if (d == INFINITY) {
			printf("inf ");
		} else {
			printf("%lu ", d);
		}

		vertex_t *p = get_vertex_predecessor(v);
		if (p == NULL) {
			printf("NULL\n");
		} else {
			printf("%s\n", get_vertex_id(p));
		}
	}
}

void save_solution(const char *out_filename, graph G, const char *source_name) {
	assert(G);
	assert(out_filename);

	FILE *file = fopen(out_filename, "w");
	if (file == NULL) {
		ShowMessage("algo:save_solution: cannot open output file", 1);
	}

	fprintf(file, "%u\n", get_dyn_table_used(G));
	fprintf(file, "%s\n", source_name);

	// On parcours tout le graph
	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *v = get_dyn_table_data(G, i);

		/* La source figure déjà sur la ligne 2 : on ne la répète pas. */
		if (strcmp(get_vertex_id(v), source_name) == 0) {
			continue;
		}

		unsigned long d = get_vertex_total_distance(v);
		fprintf(file, "%s ", get_vertex_id(v));
		if (d == INFINITY) {
			fprintf(file, "inf ");
		} else {
			fprintf(file, "%lu ", d);
		}

		vertex_t *p = get_vertex_predecessor(v);
		if (p == NULL) {
			fprintf(file, "NULL\n");
		} else {
			fprintf(file, "%s\n", get_vertex_id(p));
		}
	}
	fclose(file);
}
