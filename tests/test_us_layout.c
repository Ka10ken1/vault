#include <linux/input-event-codes.h>

#include "tests/check.h"
#include "ui/input/us_layout.h"

static char typed(uint32_t key_code, uint32_t modifiers)
{
    return us_layout_translate(key_code, modifiers).character;
}

static void test_shift_and_caps_lock(void)
{
    CHECK(typed(KEY_A, 0) == 'a');
    CHECK(typed(KEY_A, MODIFIER_SHIFT) == 'A');
    CHECK(typed(KEY_A, MODIFIER_CAPS_LOCK) == 'A');
    CHECK(typed(KEY_A, MODIFIER_CAPS_LOCK | MODIFIER_SHIFT) == 'a');

    CHECK(typed(KEY_1, MODIFIER_SHIFT) == '!');
    CHECK(typed(KEY_1, MODIFIER_CAPS_LOCK) == '1');
}

static void test_every_printable_character_can_be_typed(void)
{
    for (char wanted = ' '; wanted <= '~'; wanted++)
    {
        bool found = false;
        for (uint32_t key = 0; key <= KEY_MAX; key++)
        {
            found |= typed(key, 0) == wanted || typed(key, MODIFIER_SHIFT) == wanted;
        }
        CHECK(found);
    }
}

static void test_number_pad_needs_num_lock(void)
{
    CHECK(typed(KEY_KP7, MODIFIER_NUM_LOCK) == '7');
    CHECK(typed(KEY_KP7, MODIFIER_NUM_LOCK | MODIFIER_SHIFT) == '7');
    CHECK(typed(KEY_KP7, 0) == 0);
    CHECK(typed(KEY_A, MODIFIER_NUM_LOCK) == 'a');
}

static void test_shortcuts_do_not_type(void)
{
    CHECK(us_layout_translate(KEY_A, MODIFIER_CONTROL).key == UI_KEY_NONE);
    CHECK(us_layout_translate(KEY_C, MODIFIER_CONTROL).key == UI_KEY_COPY);
    CHECK(us_layout_translate(KEY_V, MODIFIER_CONTROL).key == UI_KEY_PASTE);
    CHECK(us_layout_translate(KEY_V, MODIFIER_CONTROL | MODIFIER_ALT).key == UI_KEY_NONE);
    CHECK(us_layout_translate(KEY_ENTER, MODIFIER_CONTROL).key == UI_KEY_NONE);
    CHECK(us_layout_translate(KEY_A, MODIFIER_ALT).key == UI_KEY_NONE);
    CHECK(us_layout_translate(KEY_A, MODIFIER_SUPER).key == UI_KEY_NONE);
}

static void test_other_keys(void)
{
    CHECK(us_layout_translate(KEY_ENTER, 0).key == UI_KEY_ENTER);
    CHECK(us_layout_translate(KEY_TAB, MODIFIER_SHIFT).key == UI_KEY_TAB);
    CHECK(us_layout_translate(KEY_LEFTSHIFT, 0).key == UI_KEY_NONE);
    CHECK(us_layout_translate(UINT32_MAX, 0).key == UI_KEY_NONE);
}

int main(void)
{
    test_shift_and_caps_lock();
    test_every_printable_character_can_be_typed();
    test_number_pad_needs_num_lock();
    test_shortcuts_do_not_type();
    test_other_keys();
    return report_checks("us_layout");
}
