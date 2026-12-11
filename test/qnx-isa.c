/*
 * QNX: every ARM64 extension cpuinfo reports must actually execute. Initialises cpuinfo, then runs one instruction
 * for each reported extension and fails on SIGILL (a false positive). Extensions not reported are skipped. Run it as
 * root and as a normal user; the result must be the same.
 */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>

#include <cpuinfo.h>

static sigjmp_buf jump_buffer;

static void on_sigill(int signal) {
	(void)signal;
	siglongjmp(jump_buffer, 1);
}

static int failures = 0;

#define CHECK(name, reported, instruction)                                                         \
	do {                                                                                          \
		if (!(reported)) {                                                                    \
			printf("%-8s not reported\n", name);                                          \
		} else if (sigsetjmp(jump_buffer, 1) == 0) {                                          \
			__asm__ volatile(".arch armv8.2-a+crypto+lse+sve\n" instruction ::: "memory", \
					 "v0", "v1", "x0", "x1");                                     \
			printf("%-8s reported, executes\n", name);                                    \
		} else {                                                                              \
			printf("%-8s reported, SIGILL  <-- false positive\n", name);                  \
			failures++;                                                                   \
		}                                                                                     \
	} while (0)

int main(void) {
	if (!cpuinfo_initialize()) {
		printf("cpuinfo_initialize() failed\n");
		return 1;
	}
	signal(SIGILL, on_sigill);
	static long word;
	(void)word;
	CHECK("neon", cpuinfo_has_arm_neon(), "add v0.4s, v0.4s, v1.4s");
	CHECK("aes", cpuinfo_has_arm_aes(), "aese v0.16b, v1.16b");
	CHECK("pmull", cpuinfo_has_arm_pmull(), "pmull v0.1q, v0.1d, v1.1d");
	CHECK("sha1", cpuinfo_has_arm_sha1(), "sha1h s0, s1");
	CHECK("sha2", cpuinfo_has_arm_sha2(), "sha256su0 v0.4s, v1.4s");
	CHECK("atomics", cpuinfo_has_arm_atomics(), "mov x1, sp\n sub x1, x1, #16\n mov x0, #1\n ldadd x0, x0, [x1]");
	CHECK("sve", cpuinfo_has_arm_sve(), "rdvl x0, #1");
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
