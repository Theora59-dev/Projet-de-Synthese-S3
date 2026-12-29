#include "test_utils.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

#include "util.h"

/* Capture temporairement stderr pour tester ShowMessage. */
static char *capture_stderr(void (*action)(void)) {
	fflush(stderr);

	int saved_fd = dup(fileno(stderr));
	if (saved_fd < 0) {
		perror("dup");
		exit(EXIT_FAILURE);
	}

	FILE *temporary_file = tmpfile();
	if (temporary_file == NULL) {
		perror("tmpfile");
		exit(EXIT_FAILURE);
	}

	if (dup2(fileno(temporary_file), fileno(stderr)) < 0) {
		perror("dup2");
		exit(EXIT_FAILURE);
	}

	action();

	fflush(stderr);
	if (dup2(saved_fd, fileno(stderr)) < 0) {
		perror("dup2");
		exit(EXIT_FAILURE);
	}
	close(saved_fd);

	fseek(temporary_file, 0, SEEK_END);
	long size = ftell(temporary_file);
	rewind(temporary_file);

	char *buffer = malloc((size_t)size + 1);
	if (buffer == NULL) {
		perror("malloc");
		exit(EXIT_FAILURE);
	}

	size_t read_count = fread(buffer, 1, (size_t)size, temporary_file);
	buffer[read_count] = '\0';
	fclose(temporary_file);

	return buffer;
}

static void show_message_action(void) { ShowMessage("message de test", 0); }

static void test_show_message(void) {
	char *output = capture_stderr(show_message_action);
	TEST_ASSERT_STR_EQ("message de test\n", output);
	free(output);

	/* Avec interrupt = 1, le programme doit se terminer en échec. */
	fflush(stdout);
	pid_t pid = fork();
	if (pid < 0) {
		perror("fork");
		exit(EXIT_FAILURE);
	}

	if (pid == 0) {
		int devnull = open("/dev/null", O_WRONLY);
		if (devnull >= 0) {
			dup2(devnull, fileno(stderr));
			close(devnull);
		}
		ShowMessage("message fatal", 1);
		/* Ne doit jamais être atteint. */
		_exit(EXIT_SUCCESS);
	}

	int status = 0;
	if (waitpid(pid, &status, 0) < 0) {
		perror("waitpid");
		exit(EXIT_FAILURE);
	}

	TEST_ASSERT(WIFEXITED(status));
	TEST_ASSERT_EQ_INT(EXIT_FAILURE, WEXITSTATUS(status));
}

/* Les macros min/max utilisent des extensions GNU (__typeof__, ({ ... })). */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
static void test_min_max(void) {
	int a = 3;
	int b = 7;

	TEST_ASSERT_EQ_INT(7, max(a, b));
	TEST_ASSERT_EQ_INT(3, min(a, b));
	TEST_ASSERT_EQ_INT(5, max(5, 5));
	TEST_ASSERT_EQ_INT(5, min(5, 5));

	double x = -1.5;
	double y = 2.5;
	TEST_ASSERT(max(x, y) == 2.5);
	TEST_ASSERT(min(x, y) == -1.5);
}
#pragma GCC diagnostic pop

static void test_int_functions(void) {
	int a = 3;
	int b = 5;
	int c = 3;

	TEST_ASSERT(intSmallerThan(&a, &b));
	TEST_ASSERT(!intSmallerThan(&b, &a));
	TEST_ASSERT(intGreaterThan(&b, &a));
	TEST_ASSERT(!intGreaterThan(&a, &b));
	TEST_ASSERT(intEqualTo(&a, &c));
	TEST_ASSERT(!intEqualTo(&a, &b));

	test_capture_t capture = test_capture_begin();
	viewInt(&a);
	char *output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("3", output);
	free(output);

	capture = test_capture_begin();
	viewInt(NULL);
	output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("NULL", output);
	free(output);

	int *allocated = test_new_int(9);
	freeInt(allocated);
}

static void test_uint_functions(void) {
	unsigned int a = 10;
	unsigned int b = 10;
	unsigned int c = 11;

	TEST_ASSERT(UIntEqualTo(&a, &b));
	TEST_ASSERT(!UIntEqualTo(&a, &c));

	test_capture_t capture = test_capture_begin();
	viewUInt(&a);
	char *output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("10", output);
	free(output);

	capture = test_capture_begin();
	viewUInt(NULL);
	output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("NULL", output);
	free(output);

	unsigned int *allocated = malloc(sizeof(*allocated));
	TEST_ASSERT(allocated != NULL);
	if (allocated != NULL) {
		*allocated = 12;
		freeUInt(allocated);
	}
}

static void test_ulong_functions(void) {
	unsigned long a = 123456789UL;
	unsigned long b = 123456789UL;
	unsigned long c = 987654321UL;

	TEST_ASSERT(ULongEqualTo(&a, &b));
	TEST_ASSERT(!ULongEqualTo(&a, &c));

	test_capture_t capture = test_capture_begin();
	viewULong(&a);
	char *output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("123456789", output);
	free(output);

	capture = test_capture_begin();
	viewULong(NULL);
	output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("NULL", output);
	free(output);

	unsigned long *allocated = malloc(sizeof(*allocated));
	TEST_ASSERT(allocated != NULL);
	if (allocated != NULL) {
		*allocated = 42;
		freeULong(allocated);
	}
}

static void test_double_functions(void) {
	double a = 1.5;
	double b = 2.5;
	double c = 1.5;

	TEST_ASSERT(doubleSmallerThan(&a, &b));
	TEST_ASSERT(!doubleSmallerThan(&b, &a));
	TEST_ASSERT(doubleGreaterThan(&b, &a));
	TEST_ASSERT(!doubleGreaterThan(&a, &b));

	test_capture_t capture = test_capture_begin();
	viewDouble(&a);
	char *output = test_capture_end(&capture);
	TEST_ASSERT_STR_EQ("1.500000", output);
	free(output);

	(void)c;

	double *allocated = malloc(sizeof(*allocated));
	TEST_ASSERT(allocated != NULL);
	if (allocated != NULL) {
		*allocated = 2.5;
		freeDouble(allocated);
	}
}

int main(void) {
	printf("=== Tests de util.h ===\n");

	test_min_max();
	test_show_message();
	test_int_functions();
	test_uint_functions();
	test_ulong_functions();
	test_double_functions();

	return test_summary("util");
}
