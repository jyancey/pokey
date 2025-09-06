/* Small driver used by the Makefile `run_one` helper.
 * The Makefile compiles this with -DRUNNER=run_<stem>_test so the
 * preprocessor replaces RUNNER with the appropriate function name.
 */

#include <stdlib.h>

/* RUNNER should be defined by the compiler commandline, e.g.
 * -DRUNNER=run_make_unmake_test
 */
extern int RUNNER(void);

int main(void) { return RUNNER(); }
