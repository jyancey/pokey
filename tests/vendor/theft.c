/* Minimal Theft-like implementation for running simple property trials.
 * Not a complete Theft replacement; intended only to provide randomized
 * trials for early property-based tests in Pokey.
 */
#include "theft.h"
#include <stdlib.h>

int theft_run_trials(theft_property prop, void *arg, size_t trials) {
    for (size_t i = 0; i < trials; ++i) {
        /* In a full implementation we'd generate inputs; here we call the
         * property with a NULL state and let the property itself pull from
         * rand()/other helpers in tests. */
        int ok = prop(arg, NULL);
        if (!ok) {
            return (int)(i + 1); /* non-zero indicates the failing trial */
        }
    }
    return 0;
}
