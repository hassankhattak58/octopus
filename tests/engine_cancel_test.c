/* Host-only cancellation test with a harmless text action and mock keyboard. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "script_engine.h"
#include "octopus_config.h"

static unsigned typing_interval = 35;

void octopus_config_get(octopus_config_t *out)
{
    octopus_config_defaults(out);
    out->typing_interval_ms = typing_interval;
}

void octopus_config_defaults(octopus_config_t *out)
{
    memset(out, 0, sizeof(*out));
    out->typing_interval_ms = 35;
}

static int reports;
static int releases;
static bool key_held;
static bool cancel_on_delay;

void vTaskDelay(unsigned ticks)
{
    (void)ticks;
    if (cancel_on_delay) {
        cancel_on_delay = false;
        octopus_engine_request_cancel();
    }
}

static bool ready(void) { return true; }
static bool report(uint8_t modifier, uint8_t key)
{
    (void)modifier;
    ++reports;
    key_held = key != 0;
    return true;
}
static void release_all(void) { ++releases; key_held = false; }

int main(void)
{
    const octopus_keyboard_transport_t transport = {
        .name = "mock", .ready = ready, .report = report, .release_all = release_all,
    };
    octopus_script_t script = {0};
    memcpy(script.text, "Hello", 5);
    script.actions[0].type = OCTOPUS_ACT_TEXT;
    script.actions[0].text_length = 5;
    script.actions[0].line = 1;
    script.action_count = 1;

    octopus_engine_reset_cancel();
    cancel_on_delay = true;
    assert(!octopus_engine_execute(&script, &transport));
    assert(octopus_engine_cancel_requested());
    assert(reports == 1 && releases >= 1 && !key_held);

    octopus_engine_reset_cancel();
    reports = releases = 0;
    script.actions[0].text_length = 1;
    assert(octopus_engine_execute(&script, &transport));
    assert(reports == 1 && releases >= 1 && !key_held);
    reports = releases = 0;
    typing_interval = 1000;
    memset(script.text, 'A', 40);
    script.actions[0].text_length = 40;
    assert(!octopus_engine_execute(&script, &transport));
    assert(releases >= 1 && !key_held);
    puts("Engine cancellation and runtime tests passed");
    return 0;
}
