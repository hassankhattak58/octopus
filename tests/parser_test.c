/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ducky_script.h"

static octopus_script_t script;
static octopus_script_error_t error;

static bool parse(const char *text)
{
    return octopus_script_parse(&script, text, strlen(text), &error);
}

static void test_text_line(size_t line_bytes, bool crlf)
{
    char source[500];
    const char *prefix = "REM demo\nSTRING ";
    const size_t prefix_length = strlen(prefix);
    memcpy(source, prefix, prefix_length);
    memset(source + prefix_length, 'A', line_bytes - 7);
    size_t length = prefix_length + line_bytes - 7;
    if (crlf) source[length++] = '\r';
    source[length++] = '\n';
    assert(octopus_script_parse(&script, source, length, &error));
    assert(error.line == 0 && error.message[0] == 0);
    assert(script.actions[0].text_length == line_bytes - 7);
}

static void test_long_command(void)
{
    char source[300];
    memcpy(source, "REM demo\nGUI ", 13);
    memset(source + 13, 'A', 253);
    source[266] = '\n';
    assert(!octopus_script_parse(&script, source, 267, &error));
    assert(error.line == 2);
    assert(strstr(error.message, "Command line too long"));
    assert(strstr(error.message, "257 bytes (max 256)"));
}

int main(void)
{
    assert(parse("REM Demo\r\nDEFAULT_DELAY 25\r\nGUI r\r\nDELAY 500\r\nSTRINGLN Hello, Octupus!\r\n"));
    assert(script.action_count == 3);
    assert(script.actions[0].modifier == 8 && script.actions[0].key == 21);
    assert(script.actions[1].type == OCTOPUS_ACT_DELAY && script.actions[1].delay_ms == 500);
    assert(script.actions[2].newline);
    assert(parse("CTRL ALT DELETE\nTAB\nSPACE\nBACKSPACE\nESC\nUP\nDOWN\nLEFT\nRIGHT\n"));
    assert(script.action_count == 9);
    assert(script.actions[0].modifier == 5 && script.actions[0].key == 76);
    assert(!parse("DELAY nope\n") && error.line == 1);
    assert(!parse("STRING non-ASCII: \xC3\xA9\n") && error.line == 1);
    assert(!parse("GUI\n") && error.line == 1);
    assert(!parse("DELAY 10001\n") && error.line == 1);
    assert(!parse("DELAY 10000\nDELAY 10000\nDELAY 10000\nDELAY 10000\nDELAY 10000\nDELAY 10000\nDELAY 1\n") && error.line == 7);
    test_text_line(255, false);
    test_text_line(256, false);
    test_text_line(257, false);
    test_text_line(256, true);
    test_text_line(257, true);
    test_text_line(357, false);
    test_text_line(357, true);
    test_long_command();
    char long_stringln[400];
    memcpy(long_stringln, "STRINGLN ", 9);
    memset(long_stringln + 9, 'A', 350);
    long_stringln[359] = '\n';
    assert(octopus_script_parse(&script, long_stringln, 360, &error));
    assert(script.actions[0].newline && script.actions[0].text_length == 350);
    char long_comment[400];
    memcpy(long_comment, "REM ", 4);
    memset(long_comment + 4, 'A', 350);
    memcpy(long_comment + 354, "\nSTRING Hi\n", 11);
    assert(octopus_script_parse(&script, long_comment, 365, &error));
    assert(script.action_count == 1);
    char over_runtime[1000];
    memcpy(over_runtime, "STRING ", 7);
    memset(over_runtime + 7, 'A', 900);
    over_runtime[907] = '\n';
    assert(!octopus_script_parse(&script, over_runtime, 908, &error));
    assert(error.line == 1 && strstr(error.message, "Estimated runtime"));
    char many_keys[130 * 6] = {0};
    for (size_t i = 0; i < 129; ++i) memcpy(many_keys + i * 6, "ENTER\n", 6);
    assert(octopus_script_parse(&script, many_keys, 128 * 6, &error));
    assert(script.action_count == OCTOPUS_MAX_ACTIONS);
    assert(!octopus_script_parse(&script, many_keys, 129 * 6, &error));
    assert(error.line == 129 && strstr(error.message, "Too many actions"));
    char oversized[OCTOPUS_MAX_SCRIPT_BYTES + 1];
    memset(oversized, 'A', sizeof(oversized));
    assert(!octopus_script_parse(&script, oversized, sizeof(oversized), &error));
    assert(error.line == 0 && strstr(error.message, "8193 bytes (max 8192)"));
    uint8_t mod, key;
    assert(octopus_ascii_to_hid('!', &mod, &key) && mod == 2 && key == 30);
    puts("DuckyScript parser tests passed");
    return 0;
}
