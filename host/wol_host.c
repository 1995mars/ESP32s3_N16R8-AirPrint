// Host tests for components/wol_core: MAC parsing, magic packet, Telegram commands.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "wol_core.h"

static const uint8_t M[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

static void test_parse_mac(void)
{
    uint8_t m[6];
    assert(wol_parse_mac("aa-bb-cc-dd-ee-ff", m) && !memcmp(m, M, 6));
    assert(wol_parse_mac(" AA:BB:CC:DD:EE:FF ", m) && !memcmp(m, M, 6));
    assert(wol_parse_mac("AABBCCDDEEFF", m) && !memcmp(m, M, 6));
    assert(wol_parse_mac("01:23:45:67:89:ab", m) && m[0] == 0x01 && m[5] == 0xAB);
    assert(!wol_parse_mac("AA:BB:CC:DD:EE", m));
    assert(!wol_parse_mac("GG:BB:CC:DD:EE:FF", m));
    assert(!wol_parse_mac("", m));
    assert(!wol_parse_mac(NULL, m));
    assert(!wol_parse_mac("AA:BB:CC:DD:EE:FF:00", m));
    assert(!wol_parse_mac("AA:BB-CC:DD:EE:FF", m));
    assert(!wol_parse_mac("AA.BB.CC.DD.EE.FF", m));
}

static void test_format_mac(void)
{
    char s[18];
    wol_format_mac(M, s);
    assert(!strcmp(s, "AA:BB:CC:DD:EE:FF"));
}

static void test_packet(void)
{
    uint8_t p[WOL_PACKET_LEN];
    memset(p, 0, sizeof(p));
    assert(wol_build_packet(M, p) == 102);
    for (int i = 0; i < 6; i++)
        assert(p[i] == 0xFF);
    for (int k = 0; k < 16; k++)
        for (int i = 0; i < 6; i++)
            assert(p[6 + k * 6 + i] == M[i]);
}

static void test_commands(void)
{
    assert(tg_parse_command("/bat") == TG_CMD_WAKE);
    assert(tg_parse_command("/BAT") == TG_CMD_WAKE);
    assert(tg_parse_command("/bat@MyHomeBot") == TG_CMD_WAKE);
    assert(tg_parse_command("/bat ngay") == TG_CMD_WAKE);
    assert(tg_parse_command("/trangthai") == TG_CMD_STATUS);
    assert(tg_parse_command("/TrangThai@ESP32_Home_VN_bot") == TG_CMD_STATUS);
    assert(tg_parse_command("/start") == TG_CMD_START);
    assert(tg_parse_command("/help") == TG_CMD_HELP);
    assert(tg_parse_command("/list") == TG_CMD_LIST);
    assert(tg_parse_command("/List@MyHomeBot") == TG_CMD_LIST);
    assert(tg_parse_command("/danhsach") == TG_CMD_LIST);
    assert(tg_parse_command("bat") == TG_CMD_NONE);
    assert(tg_parse_command("/batx") == TG_CMD_NONE);
    assert(tg_parse_command("") == TG_CMD_NONE);
    assert(tg_parse_command(NULL) == TG_CMD_NONE);
    assert(tg_parse_command("/averyveryverylongcommandname") == TG_CMD_NONE);
}

static void test_names(void)
{
    char n[WOL_NAME_MAX];
    assert(wol_clean_name("  Máy kế toán ", n) && !strcmp(n, "Máy kế toán"));
    assert(!wol_clean_name("", n) && !wol_clean_name("   ", n) && !wol_clean_name(NULL, n));
    assert(!wol_clean_name("a\nb", n));
    char s[WOL_NAME_MAX + 1];
    memset(s, 'x', sizeof(s));
    s[WOL_NAME_MAX] = 0;
    assert(!wol_clean_name(s, n));
    s[WOL_NAME_MAX - 1] = 0;
    assert(wol_clean_name(s, n) && strlen(n) == WOL_NAME_MAX - 1);
}

static void test_wake_data(void)
{
    char d[TG_WAKE_DATA_LEN];
    uint8_t m[6];
    tg_format_wake_data(M, d);
    assert(!strcmp(d, "w:AABBCCDDEEFF"));
    assert(tg_parse_wake_data(d, m) && !memcmp(m, M, 6));
    assert(!tg_parse_wake_data("AABBCCDDEEFF", m));
    assert(!tg_parse_wake_data("w:AABBCCDDEEF", m));
    assert(!tg_parse_wake_data("w:AABBCCDDEEGG", m));
    assert(!tg_parse_wake_data("", m) && !tg_parse_wake_data(NULL, m));

    assert(tg_parse_command("/menu") == TG_CMD_MENU);
    assert(tg_parse_command("/Menu@MyHomeBot") == TG_CMD_MENU);
    assert(tg_parse_action("wall", m) == TG_ACT_WAKE_ALL);
    assert(tg_parse_action("r", m) == TG_ACT_REFRESH);
    assert(tg_parse_action("m:list", m) == TG_ACT_LIST);
    assert(tg_parse_action("m:status", m) == TG_ACT_STATUS);
    assert(tg_parse_action(d, m) == TG_ACT_WAKE && !memcmp(m, M, 6));
    assert(tg_parse_action("", m) == TG_ACT_NONE);
    assert(tg_parse_action(NULL, m) == TG_ACT_NONE);
    assert(tg_parse_action("w:zz", m) == TG_ACT_NONE);
}

int main(void)
{
    test_names();
    test_wake_data();
    test_parse_mac();
    test_format_mac();
    test_packet();
    test_commands();
    puts("wol_host: all tests passed");
    return 0;
}
