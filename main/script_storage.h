/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "ducky_script.h"

#define OCTOPUS_MAX_SCRIPTS 16
#define OCTOPUS_SCRIPT_NAME_BYTES 48

typedef struct {
    char names[OCTOPUS_MAX_SCRIPTS][OCTOPUS_SCRIPT_NAME_BYTES];
    size_t count;
} octopus_script_catalog_t;

bool octopus_storage_init(octopus_script_catalog_t *catalog);
bool octopus_storage_load(const char *name, octopus_script_t *script, octopus_script_error_t *error);
