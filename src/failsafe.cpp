/**
 * @file failsafe.cpp
 * @brief Slave node - loss-of-signal failsafe.
 */

#include "failsafe.h"

#if NODE_ROLE == SLAVE

#include "link.h"
#include "log.h"
#include "outputs.h"

// Tripped until the first command arrives: an unheard-from slave is in the
// same position as one that has lost a working link.
static bool s_tripped = true;

void failsafe_init(void)
{
    s_tripped = true;
    LOGI("Failsafe armed, timeout %dms", FAILSAFE_TIMEOUT_MS);
}

void failsafe_task(void)
{
    const bool expired = (link_since_last_rx() >= FAILSAFE_TIMEOUT_MS);

    if (expired && !s_tripped) {
        LOGW("FAILSAFE: no command for %dms - driving outputs safe", FAILSAFE_TIMEOUT_MS);
        s_tripped = true;
    } else if (!expired && s_tripped) {
        LOGI("Failsafe cleared: commands are arriving again");
        s_tripped = false;
    }

    // Reassert the safe state on every pass while tripped, so that a stray
    // command accepted just before the trip cannot leave an output energised.
    if (s_tripped)
        outputs_go_safe();
}

bool failsafe_tripped(void)
{
    return s_tripped;
}

#endif // NODE_ROLE == SLAVE
