/* SPDX-License-Identifier: MIT */
#include "script_engine.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "octopus_config.h"
#include <stdatomic.h>

static volatile bool s_running;
static atomic_bool s_cancel_requested;

void octopus_engine_reset_cancel(void) { atomic_store(&s_cancel_requested, false); }
void octopus_engine_request_cancel(void) { atomic_store(&s_cancel_requested, true); }
bool octopus_engine_cancel_requested(void) { return atomic_load(&s_cancel_requested); }

static bool wait_ms(unsigned milliseconds, uint32_t *remaining_ms)
{
    while (milliseconds) {
        if (octopus_engine_cancel_requested() || !*remaining_ms) return false;
        unsigned slice = milliseconds > 10 ? 10 : milliseconds;
        if (slice > *remaining_ms) slice = *remaining_ms;
        vTaskDelay(pdMS_TO_TICKS(slice) ? pdMS_TO_TICKS(slice) : 1);
        milliseconds -= slice;
        *remaining_ms -= slice;
    }
    return !octopus_engine_cancel_requested();
}

static bool send_key(const octopus_keyboard_transport_t *transport, uint8_t modifier,
                     uint8_t key, uint32_t *remaining_ms)
{
    if (octopus_engine_cancel_requested() || !*remaining_ms || !transport->ready() ||
        !transport->report(modifier, key)) return false;
    octopus_config_t settings;
    octopus_config_get(&settings);
    unsigned interval = settings.typing_interval_ms;
    bool completed = wait_ms(interval, remaining_ms);
    transport->release_all();
    return completed && wait_ms(interval, remaining_ms) && transport->ready();
}

bool octopus_engine_execute(const octopus_script_t *script, const octopus_keyboard_transport_t *transport)
{
    if (s_running || !script || !transport || !transport->ready()) return false;
    s_running = true;
    bool success = !octopus_engine_cancel_requested();
    uint32_t remaining_ms = OCTOPUS_MAX_RUNTIME_MS;
    for (size_t i = 0; i < script->action_count && success; ++i) {
        const octopus_action_t *action = &script->actions[i];
        if (action->type == OCTOPUS_ACT_DELAY) success = wait_ms(action->delay_ms, &remaining_ms);
        else if (action->type == OCTOPUS_ACT_KEY) success = send_key(transport, action->modifier, action->key, &remaining_ms);
        else {
            for (size_t j = 0; j < action->text_length && success; ++j) {
                uint8_t modifier, key;
                success = octopus_ascii_to_hid(script->text[action->text_offset + j], &modifier, &key) && send_key(transport, modifier, key, &remaining_ms);
            }
            if (success && action->newline) success = send_key(transport, 0, 40, &remaining_ms);
        }
        if (success && action->type != OCTOPUS_ACT_DELAY) success = wait_ms(action->delay_ms, &remaining_ms);
        if (!success) ESP_LOGW("OCTOPUS_ENGINE", "%s at line %u",
                               octopus_engine_cancel_requested() ? "Cancelled" :
                               !remaining_ms ? "Runtime budget reached" : "Stopped", action->line);
    }
    transport->release_all();
    s_running = false;
    return success;
}
