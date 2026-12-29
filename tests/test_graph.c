#include "test_utils.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "algo.h"
#include "aliases.h"
#include "dyntable.h"
#include "graph.h"
#include "list.h"
#include "util.h"

/*
 * Tests de graph.h et algo.h.
 *
 * Graphe de test :
 *
 *       1       2
 *   A ----- B ----- C
 *   |       |       |
 *   | 5     | 10    | 1
 *   +-------+       |
 *           |       |
 *           E ----- D
 *              3
 *
 * Plus court chemin depuis A :
 *   A = 0, B = 1, C = 3, D = 4, E = 7
 */

#define INFINITY_DISTANCE ULONG_MAX
#define NO_DICT_POSITION UINT_MAX

static char *write_temporary_file(const char *content) {
	char template[] = "/tmp/opencode/test_graph_XXXXXX";
	int fd = mkstemp(template);
	if (fd < 0) {
		perror("mkstemp");
		exit(EXIT_FAILURE);
	}

	FILE *file = fdopen(fd, "w");
	if (file == NULL) {
		perror("fdopen");
		close(fd);
		exit(EXIT_FAILURE);
	}

	if (fputs(content, file) == EOF || fclose(file) != 0) {
		perror("écriture du fichier temporaire");
		exit(EXIT_FAILURE);
	}

	char *path = strdup(template);
	if (path == NULL) {
		perror("strdup");
		exit(EXIT_FAILURE);
	}

	return path;
}

static char *read_test_data(const char *path) {
	FILE *file = fopen(path, "r");
	if (file == NULL) {
		perror(path);
		exit(EXIT_FAILURE);
	}

	if (fseek(file, 0, SEEK_END) != 0) {
		perror(path);
		fclose(file);
		exit(EXIT_FAILURE);
	}
	long length = ftell(file);
	if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
		perror(path);
		fclose(file);
		exit(EXIT_FAILURE);
	}

	char *content = malloc((size_t)length + 1);
	if (content == NULL) {
		perror("malloc");
		fclose(file);
		exit(EXIT_FAILURE);
	}
	size_t count = fread(content, 1, (size_t)length, file);
	if (count != (size_t)length || ferror(file)) {
		perror(path);
		free(content);
		fclose(file);
		exit(EXIT_FAILURE);
	}
	content[count] = '\0';
	fclose(file);
	return content;
}

static vertex_t *find_vertex(graph G, const char *id) {
	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *V = get_dyn_table_data(G, i);
		if (strcmp(get_vertex_id(V), id) == 0) {
			return V;
		}
	}
	return NULL;
}

static void check_graph_structure(graph G) {
	TEST_ASSERT(G != NULL);
	if (G == NULL) {
		return;
	}

	TEST_ASSERT_EQ_INT(5, get_dyn_table_used(G));

	const char *expected_ids[] = {"A", "B", "C", "D", "E"};
	for (unsigned int i = 0; i < 5; i++) {
		vertex_t *V = get_dyn_table_data(G, i);
		TEST_ASSERT_STR_EQ(expected_ids[i], get_vertex_id(V));
		TEST_ASSERT(get_vertex_incidence_list(V) != NULL);
	}
}

static void test_vertex_and_edge(void) {
	vertex_t A = {.id = "A"};
	vertex_t B = {.id = "B"};

	/* Arête isolée. */
	edge_t *E = malloc(sizeof(*E));
	TEST_ASSERT(E != NULL);
	if (E != NULL) {
		E->U = &A;
		E->V = &B;
		E->distance = 7;

		TEST_ASSERT_EQ_PTR(&A, get_edge_endpoint_U(E));
		TEST_ASSERT_EQ_PTR(&B, get_edge_endpoint_V(E));
		TEST_ASSERT_EQ_INT(7, get_edge_distance(E));

		test_capture_t capture = test_capture_begin();
		view_edge(E);
		char *output = test_capture_end(&capture);
		TEST_ASSERT_STR_EQ("[(A,B),7]", output);
		free(output);

		delete_edge(E);
	}

	/* Sommet isolé. */
	vertex_t *V = calloc(1, sizeof(*V));
	TEST_ASSERT(V != NULL);
	if (V == NULL) {
		return;
	}
	V->id = strdup("X");
	V->incidence_list = new_list();

	vertex_t predecessor = {.id = "P"};

	TEST_ASSERT_STR_EQ("X", get_vertex_id(V));
	TEST_ASSERT_EQ_PTR(V->incidence_list, get_vertex_incidence_list(V));
	TEST_ASSERT_EQ_INT(0, get_list_size(get_vertex_incidence_list(V)));

	set_vertex_total_distance(V, 42);
	set_vertex_predecessor(V, &predecessor);
	set_vertex_dict_position(V, 3);

	TEST_ASSERT_EQ_INT(42, get_vertex_total_distance(V));
	TEST_ASSERT_EQ_PTR(&predecessor, get_vertex_predecessor(V));
	TEST_ASSERT_EQ_INT(3, get_vertex_dict_position(V));

	edge_t incident = {.U = V, .V = &predecessor, .distance = 5};
	vertex_add_incident_edge(V, &incident);
	TEST_ASSERT_EQ_INT(1, get_list_size(get_vertex_incidence_list(V)));
	TEST_ASSERT_EQ_PTR(&incident, get_list_node_data(get_list_head(
	                                  get_vertex_incidence_list(V))));

	test_capture_t capture = test_capture_begin();
	view_vertex(V);
	char *output = test_capture_end(&capture);
	TEST_ASSERT(output != NULL);
	if (output != NULL) {
		TEST_ASSERT(strstr(output, "Vertex : X") != NULL);
		TEST_ASSERT(strstr(output, "total_distance = 42") != NULL);
		TEST_ASSERT(strstr(output, "predecessor = P") != NULL);
		TEST_ASSERT(strstr(output, "dict position = 3") != NULL);
		TEST_ASSERT(strstr(output, "[(X,P),5]") != NULL);
	}
	free(output);

	/* delete_vertex libère l'identifiant, la liste et le sommet, mais pas
	 * l'arête (elle est sur la pile ici). */
	delete_vertex(V);
}

static void test_read_graph(const char *path) {
	graph G = read_graph(path);

	check_graph_structure(G);
	if (G == NULL) {
		return;
	}

	/* Toutes les arêtes sont trouvées une seule fois. */
	list_t *edges = get_graph_edges(G);
	TEST_ASSERT_EQ_INT(6, get_list_size(edges));

	int found_ab = 0;
	int found_bc = 0;
	int found_ac = 0;
	int found_cd = 0;
	int found_de = 0;
	int found_be = 0;

	list_node_t *current = get_list_head(edges);
	while (current != NULL) {
		edge_t *E = get_list_node_data(current);
		vertex_t *U = get_edge_endpoint_U(E);
		vertex_t *V = get_edge_endpoint_V(E);
		unsigned int d = get_edge_distance(E);

		if ((strcmp(get_vertex_id(U), "A") == 0 &&
		     strcmp(get_vertex_id(V), "B") == 0 && d == 1) ||
		    (strcmp(get_vertex_id(U), "B") == 0 &&
		     strcmp(get_vertex_id(V), "A") == 0 && d == 1)) {
			found_ab = 1;
		}
		if ((strcmp(get_vertex_id(U), "B") == 0 &&
		     strcmp(get_vertex_id(V), "C") == 0 && d == 2) ||
		    (strcmp(get_vertex_id(U), "C") == 0 &&
		     strcmp(get_vertex_id(V), "B") == 0 && d == 2)) {
			found_bc = 1;
		}
		if ((strcmp(get_vertex_id(U), "A") == 0 &&
		     strcmp(get_vertex_id(V), "C") == 0 && d == 5) ||
		    (strcmp(get_vertex_id(U), "C") == 0 &&
		     strcmp(get_vertex_id(V), "A") == 0 && d == 5)) {
			found_ac = 1;
		}
		if ((strcmp(get_vertex_id(U), "C") == 0 &&
		     strcmp(get_vertex_id(V), "D") == 0 && d == 1) ||
		    (strcmp(get_vertex_id(U), "D") == 0 &&
		     strcmp(get_vertex_id(V), "C") == 0 && d == 1)) {
			found_cd = 1;
		}
		if ((strcmp(get_vertex_id(U), "D") == 0 &&
		     strcmp(get_vertex_id(V), "E") == 0 && d == 3) ||
		    (strcmp(get_vertex_id(U), "E") == 0 &&
		     strcmp(get_vertex_id(V), "D") == 0 && d == 3)) {
			found_de = 1;
		}
		if ((strcmp(get_vertex_id(U), "B") == 0 &&
		     strcmp(get_vertex_id(V), "E") == 0 && d == 10) ||
		    (strcmp(get_vertex_id(U), "E") == 0 &&
		     strcmp(get_vertex_id(V), "B") == 0 && d == 10)) {
			found_be = 1;
		}

		current = get_successor(current);
	}

	TEST_ASSERT(found_ab && found_bc && found_ac && found_cd && found_de &&
	            found_be);

	delete_list(edges, NULL);
	delete_graph(G);
}

static void test_view_graph(const char *path) {
	graph G = read_graph(path);

	test_capture_t capture = test_capture_begin();
	view_graph(G);
	char *output = test_capture_end(&capture);

	TEST_ASSERT(output != NULL);
	if (output != NULL) {
		TEST_ASSERT(strstr(output, "GRAPH of 5 vertices") != NULL);
		TEST_ASSERT(strstr(output, "Vertex : A") != NULL);
		TEST_ASSERT(strstr(output, "[(A,B),1]") != NULL);
		TEST_ASSERT(strstr(output, "[(B,E),10]") != NULL);
	}
	free(output);

	delete_graph(G);
}

static void test_reset_graph(const char *path) {
	graph G = read_graph(path);

	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *V = get_dyn_table_data(G, i);
		set_vertex_total_distance(V, 123);
		set_vertex_predecessor(V, get_dyn_table_data(G, 0));
		set_vertex_dict_position(V, i);
	}

	reset_graph(G);

	for (unsigned int i = 0; i < get_dyn_table_used(G); i++) {
		vertex_t *V = get_dyn_table_data(G, i);
		TEST_ASSERT_EQ_INT(INFINITY_DISTANCE, get_vertex_total_distance(V));
		TEST_ASSERT_EQ_PTR(NULL, get_vertex_predecessor(V));
		TEST_ASSERT_EQ_INT(NO_DICT_POSITION, get_vertex_dict_position(V));
	}

	delete_graph(G);
}

static void check_dijkstra_result(graph G) {
	struct {
		const char *id;
		unsigned long distance;
		const char *predecessor;
	} expected[] = {
	    {"A", 0, NULL}, {"B", 1, "A"}, {"C", 3, "B"},
	    {"D", 4, "C"},  {"E", 7, "D"},
	};

	for (unsigned int i = 0; i < 5; i++) {
		vertex_t *V = find_vertex(G, expected[i].id);
		TEST_ASSERT(V != NULL);
		if (V == NULL) {
			continue;
		}

		TEST_ASSERT_EQ_INT(expected[i].distance,
		                   get_vertex_total_distance(V));

		vertex_t *predecessor = get_vertex_predecessor(V);
		if (expected[i].predecessor == NULL) {
			TEST_ASSERT_EQ_PTR(NULL, predecessor);
		} else {
			TEST_ASSERT(predecessor != NULL);
			if (predecessor != NULL) {
				TEST_ASSERT_STR_EQ(expected[i].predecessor,
				                   get_vertex_id(predecessor));
			}
		}
	}
}

static void test_dijkstra(const char *path) {
	for (int heap_type = 0; heap_type <= 2; heap_type++) {
		graph G = read_graph(path);

		Dijkstra(G, "A", heap_type);
		check_dijkstra_result(G);

		reset_graph(G);
		delete_graph(G);
	}
}

static void test_solution_output(const char *path) {
	graph G = read_graph(path);
	Dijkstra(G, "A", 0);

	test_capture_t capture = test_capture_begin();
	view_solution(G, "A");
	char *output = test_capture_end(&capture);

	char *expected_view = read_test_data("graph_solution_view.txt");
	TEST_ASSERT_STR_EQ(expected_view, output);
	free(expected_view);
	free(output);

	char *output_path = write_temporary_file("");
	FILE *empty = fopen(output_path, "w");
	if (empty != NULL) {
		fclose(empty);
	}

	save_solution(output_path, G, "A");

	FILE *file = fopen(output_path, "r");
	TEST_ASSERT(file != NULL);
	if (file != NULL) {
		char buffer[512];
		size_t read_count = fread(buffer, 1, sizeof(buffer) - 1, file);
		buffer[read_count] = '\0';

		char *expected_saved = read_test_data("graph_solution_saved.txt");
		TEST_ASSERT_STR_EQ(expected_saved, buffer);
		free(expected_saved);
		fclose(file);
	}

	unlink(output_path);
	free(output_path);
	delete_graph(G);
}

int main(void) {
	printf("=== Tests de graph.h et algo.h ===\n");

	const char *path = "graph_test.txt";

	test_vertex_and_edge();
	test_read_graph(path);
	test_view_graph(path);
	test_reset_graph(path);
	test_dijkstra(path);
	test_solution_output(path);

	return test_summary("graph/algo");
}
