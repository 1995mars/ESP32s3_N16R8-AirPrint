#include "wol_core.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int hexval(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    c = (char)tolower((unsigned char)c);
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

bool wol_parse_mac(const char *s, uint8_t mac[6])
{
    if (!s)
        return false;
    while (isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len && isspace((unsigned char)s[len - 1]))
        len--;
    char sep = 0;
    if (len == 17) {
        sep = s[2];
        if (sep != ':' && sep != '-')
            return false;
    } else if (len != 12) {
        return false;
    }
    size_t step = sep ? 3 : 2;
    for (int i = 0; i < 6; i++) {
        const char *p = s + i * step;
        int hi = hexval(p[0]), lo = hexval(p[1]);
        if (hi < 0 || lo < 0)
            return false;
        if (sep && i < 5 && p[2] != sep)
            return false;
        mac[i] = (uint8_t)(hi << 4 | lo);
    }
    return true;
}

void wol_format_mac(const uint8_t mac[6], char out[18])
{
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

size_t wol_build_packet(const uint8_t mac[6], uint8_t out[WOL_PACKET_LEN])
{
    memset(out, 0xFF, 6);
    for (int k = 0; k < 16; k++)
        memcpy(out + 6 + k * 6, mac, 6);
    return WOL_PACKET_LEN;
}

bool wol_clean_name(const char *s, char out[WOL_NAME_MAX])
{
    out[0] = 0;
    if (!s)
        return false;
    while (*s == ' ')
        s++;
    size_t len = strlen(s);
    while (len && s[len - 1] == ' ')
        len--;
    if (!len || len >= WOL_NAME_MAX)
        return false;
    for (size_t i = 0; i < len; i++)
        if ((unsigned char)s[i] < 0x20 || s[i] == 0x7F)
            return false;
    memcpy(out, s, len);
    out[len] = 0;
    return true;
}

void tg_format_wake_data(const uint8_t mac[6], char out[TG_WAKE_DATA_LEN])
{
    snprintf(out, TG_WAKE_DATA_LEN, "w:%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

bool tg_parse_wake_data(const char *data, uint8_t mac[6])
{
    return data && strlen(data) == TG_WAKE_DATA_LEN - 1 && data[0] == 'w' && data[1] == ':' && wol_parse_mac(data + 2, mac);
}

tg_act_t tg_parse_action(const char *data, uint8_t mac[6])
{
    if (!data)
        return TG_ACT_NONE;
    if (!strcmp(data, "wall"))
        return TG_ACT_WAKE_ALL;
    if (!strcmp(data, "r"))
        return TG_ACT_REFRESH;
    if (!strcmp(data, "m:list"))
        return TG_ACT_LIST;
    if (!strcmp(data, "m:status"))
        return TG_ACT_STATUS;
    if (tg_parse_wake_data(data, mac))
        return TG_ACT_WAKE;
    return TG_ACT_NONE;
}

tg_cmd_t tg_parse_command(const char *text)
{
    if (!text || text[0] != '/')
        return TG_CMD_NONE;
    char word[24];
    size_t n = 0;
    for (const char *p = text + 1; *p && *p != ' ' && *p != '@' && *p != '\n'; p++) {
        if (n + 1 >= sizeof(word))
            return TG_CMD_NONE;
        word[n++] = (char)tolower((unsigned char)*p);
    }
    word[n] = 0;
    if (!strcmp(word, "bat"))
        return TG_CMD_WAKE;
    if (!strcmp(word, "list") || !strcmp(word, "danhsach"))
        return TG_CMD_LIST;
    if (!strcmp(word, "trangthai"))
        return TG_CMD_STATUS;
    if (!strcmp(word, "start"))
        return TG_CMD_START;
    if (!strcmp(word, "help"))
        return TG_CMD_HELP;
    if (!strcmp(word, "menu"))
        return TG_CMD_MENU;
    return TG_CMD_NONE;
}
