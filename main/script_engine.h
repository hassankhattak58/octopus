/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include "ducky_script.h"
#include "keyboard_transport.h"
bool octopus_engine_execute(const octopus_script_t *script, const octopus_keyboard_transport_t *transport);
