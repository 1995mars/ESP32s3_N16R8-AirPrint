// The printer drivers built into the firmware. A new driver: add its
// declaration and its entry here, its source to CMakeLists.txt (and to
// host/Makefile for the host build). The firmware picks the one that matches
// the attached printer, else CONFIG_PRINTER_DRIVER.
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "printer_driver.h"

extern const printer_driver_t canon_lbp2900_driver, canon_lbp3000_driver, canon_lbp3300_driver,
    canon_lbp3010_driver, canon_lbp3100_driver, canon_lbp3310_driver, canon_lbp6000_driver, canon_lbp6020_driver;
extern const printer_driver_t hp_p1005_driver, hp_p1006_driver, hp_p1007_driver, hp_p1008_driver,
    hp_p1505_driver, hp_m1005_driver, hp_m1120_driver,
    hp_p1102_driver, hp_p1102w_driver, hp_p1566_driver, hp_p1606dn_driver,
    hp_m1132_driver, hp_m1212nf_driver, hp_m12a_driver;
extern const printer_driver_t generic_pcl5_driver, generic_postscript_driver, generic_pcl3_driver,
    generic_pwg_driver, epson_escp24_driver;
extern const printer_driver_t brother_hl_1110_driver, brother_hl_1200_driver, brother_hl_2130_driver,
    brother_hl_l2300d_driver, brother_dcp_1510_driver, brother_dcp_l2520d_driver,
    brother_mfc_l2700d_driver, brother_brlaser_driver;
extern const printer_driver_t thermal_tspl_driver, thermal_zpl_driver, thermal_epl2_driver, thermal_cpcl_driver,
    thermal_ezpl_driver, thermal_brother_ql_driver, thermal_escpos_80_driver, thermal_escpos_58_driver;

extern const printer_driver_t canon_mg2500_driver, canon_mg2400_driver, canon_p200_driver, canon_mg2900_driver,
    canon_mg3000_driver, canon_e470_driver, canon_e460_driver, canon_ip2800_driver, canon_e3100_driver,
    canon_ts3100_driver, canon_mp230_driver, canon_ip2700_driver, canon_mp250_driver, canon_mp270_driver,
    canon_mp280_driver, canon_mp490_driver, canon_mp493_driver, canon_mp495_driver, canon_mx340_driver,
    canon_mx350_driver, canon_mx360_driver, canon_mx410_driver, canon_mx420_driver,
    canon_g1010_driver, canon_g1000_driver;

const printer_driver_t *const printer_drivers[] = {
#if defined(PRINTSERVER_PROFILE_HP_P1008)
    &hp_p1008_driver,
#elif defined(PRINTSERVER_PROFILE_HP)
    &hp_p1006_driver, &hp_p1005_driver, &hp_p1007_driver, &hp_p1008_driver,
    &hp_p1505_driver, &hp_m1005_driver, &hp_m1120_driver,
    &hp_p1102_driver, &hp_p1102w_driver, &hp_p1566_driver, &hp_p1606dn_driver,
    &hp_m1132_driver, &hp_m1212nf_driver, &hp_m12a_driver,
#elif defined(PRINTSERVER_PROFILE_CANON)
    &canon_lbp2900_driver, &canon_lbp3000_driver, &canon_lbp3300_driver,
    &canon_lbp3010_driver, &canon_lbp3100_driver, &canon_lbp3310_driver,
    &canon_lbp6000_driver, &canon_lbp6020_driver,
#elif defined(PRINTSERVER_PROFILE_PIXMA)
    &canon_mg2500_driver, &canon_mg2400_driver, &canon_p200_driver, &canon_mg2900_driver, &canon_mg3000_driver,
    &canon_e470_driver, &canon_e460_driver, &canon_ip2800_driver, &canon_e3100_driver, &canon_ts3100_driver,
    &canon_mp230_driver, &canon_ip2700_driver, &canon_mp250_driver, &canon_mp270_driver, &canon_mp280_driver,
    &canon_mp490_driver, &canon_mp493_driver, &canon_mp495_driver, &canon_mx340_driver, &canon_mx350_driver,
    &canon_mx360_driver, &canon_mx410_driver, &canon_mx420_driver, &canon_g1010_driver, &canon_g1000_driver,
#elif defined(PRINTSERVER_PROFILE_STANDARD)
    &generic_pcl5_driver, &generic_postscript_driver, &generic_pcl3_driver,
    &generic_pwg_driver, &epson_escp24_driver,
    &brother_hl_1110_driver, &brother_hl_1200_driver, &brother_hl_2130_driver,
    &brother_hl_l2300d_driver, &brother_dcp_1510_driver, &brother_dcp_l2520d_driver,
    &brother_mfc_l2700d_driver, &brother_brlaser_driver,
#elif defined(PRINTSERVER_PROFILE_THERMAL)
    &thermal_tspl_driver, &thermal_zpl_driver, &thermal_epl2_driver, &thermal_cpcl_driver,
    &thermal_ezpl_driver, &thermal_brother_ql_driver, &thermal_escpos_80_driver, &thermal_escpos_58_driver,
#else
    &canon_lbp2900_driver, &canon_lbp3000_driver, &canon_lbp3300_driver,
    &canon_lbp3010_driver, &canon_lbp3100_driver, &canon_lbp3310_driver,
    &canon_lbp6000_driver, &canon_lbp6020_driver,
    &hp_p1006_driver, &hp_p1005_driver, &hp_p1007_driver, &hp_p1008_driver,
    &hp_p1505_driver, &hp_m1005_driver, &hp_m1120_driver,
    &hp_p1102_driver, &hp_p1102w_driver, &hp_p1566_driver, &hp_p1606dn_driver,
    &hp_m1132_driver, &hp_m1212nf_driver, &hp_m12a_driver,
    &canon_mg2500_driver, &canon_mg2400_driver, &canon_p200_driver, &canon_mg2900_driver, &canon_mg3000_driver,
    &canon_e470_driver, &canon_e460_driver, &canon_ip2800_driver, &canon_e3100_driver, &canon_ts3100_driver,
    &canon_mp230_driver, &canon_ip2700_driver, &canon_mp250_driver, &canon_mp270_driver, &canon_mp280_driver,
    &canon_mp490_driver, &canon_mp493_driver, &canon_mp495_driver, &canon_mx340_driver, &canon_mx350_driver,
    &canon_mx360_driver, &canon_mx410_driver, &canon_mx420_driver, &canon_g1010_driver, &canon_g1000_driver,
    &generic_pcl5_driver, &generic_postscript_driver, &generic_pcl3_driver,
    &generic_pwg_driver, &epson_escp24_driver,
    &brother_hl_1110_driver, &brother_hl_1200_driver, &brother_hl_2130_driver,
    &brother_hl_l2300d_driver, &brother_dcp_1510_driver, &brother_dcp_l2520d_driver,
    &brother_mfc_l2700d_driver, &brother_brlaser_driver,
    &thermal_tspl_driver, &thermal_zpl_driver, &thermal_epl2_driver, &thermal_cpcl_driver,
    &thermal_ezpl_driver, &thermal_brother_ql_driver, &thermal_escpos_80_driver, &thermal_escpos_58_driver,
#endif
    NULL,
};

const printer_driver_t *printer_driver_find(const char *id)
{
    for (int i = 0; printer_drivers[i]; i++)
        if (id && !strcmp(printer_drivers[i]->id, id))
            return printer_drivers[i];
    return NULL;
}

// The value of a Device ID key ("MDL" or its long form "MODEL") into out
static void device_id_field(const char *id, const char *key, const char *long_key, char *out, size_t n)
{
    out[0] = 0;
    for (const char *p = id; p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : NULL) {
        while (*p == ' ')
            p++;
        size_t k = strlen(key), lk = strlen(long_key);
        const char *v = !strncmp(p, key, k) && p[k] == ':'            ? p + k + 1
                        : !strncmp(p, long_key, lk) && p[lk] == ':' ? p + lk + 1
                                                                      : NULL;
        if (!v)
            continue;
        size_t len = strcspn(v, ";");
        snprintf(out, n, "%.*s", (int)len, v);
        return;
    }
}

// Model names compared without case and without a trailing " series"
static bool same_model(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    if (la > 7 && !strcasecmp(a + la - 7, " series"))
        la -= 7;
    if (lb > 7 && !strcasecmp(b + lb - 7, " series"))
        lb -= 7;
    return la && la == lb && !strncasecmp(a, b, la);
}

#if !defined(PRINTSERVER_PROFILE_HP_P1008) && !defined(PRINTSERVER_PROFILE_PIXMA)
static bool contains_ci(const char *haystack, const char *needle)
{
    if (!haystack || !needle || !*needle)
        return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == nlen)
            return true;
    }
    return false;
}
#endif

const printer_driver_t *printer_driver_match(uint16_t vid, uint16_t pid, const char *device_id)
{
    for (int i = 0; printer_drivers[i]; i++)
        if (printer_drivers[i]->usb_vid && printer_drivers[i]->usb_vid == vid && printer_drivers[i]->usb_pid == pid)
            return printer_drivers[i];
    char mfg[32], mdl[64];
    device_id_field(device_id, "MFG", "MANUFACTURER", mfg, sizeof(mfg));
    device_id_field(device_id, "MDL", "MODEL", mdl, sizeof(mdl));
    for (int i = 0; printer_drivers[i] && mdl[0]; i++) {
        const printer_driver_t *d = printer_drivers[i];
        if (d->usb_mdl && same_model(d->usb_mdl, mdl) && (!mfg[0] || !d->usb_mfg || !strcasecmp(d->usb_mfg, mfg)))
            return d;
    }

#if (defined(PRINTSERVER_PROFILE_HP) && !defined(PRINTSERVER_PROFILE_HP_P1008)) || (!defined(PRINTSERVER_PROFILE_HP) && !defined(PRINTSERVER_PROFILE_CANON) && !defined(PRINTSERVER_PROFILE_PIXMA) && !defined(PRINTSERVER_PROFILE_STANDARD) && !defined(PRINTSERVER_PROFILE_THERMAL))
    // Regional / spacing variants of HP LaserJet Pro ZjStream models (e.g., "P 1102", P1106/P1108/P1109, M12w).
    if (vid == 0x03f0 || contains_ci(mfg, "HP") || contains_ci(mfg, "Hewlett")) {
        if (contains_ci(mdl, "P1102w") || contains_ci(mdl, "P 1102w"))
            return &hp_p1102w_driver;
        if (contains_ci(mdl, "P1102") || contains_ci(mdl, "P 1102") ||
            contains_ci(mdl, "P1106") || contains_ci(mdl, "P1108") || contains_ci(mdl, "P1109"))
            return &hp_p1102_driver;
        if (contains_ci(mdl, "P1566") || contains_ci(mdl, "P1560"))
            return &hp_p1566_driver;
        if (contains_ci(mdl, "P1606"))
            return &hp_p1606dn_driver;
        if (contains_ci(mdl, "M1132") || contains_ci(mdl, "M1136"))
            return &hp_m1132_driver;
        if (contains_ci(mdl, "M1212") || contains_ci(mdl, "M1214") || contains_ci(mdl, "M1217"))
            return &hp_m1212nf_driver;
        if (contains_ci(mdl, "M12a") || contains_ci(mdl, "M12w"))
            return &hp_m12a_driver;
    }
#endif

#if defined(PRINTSERVER_PROFILE_CANON) || (!defined(PRINTSERVER_PROFILE_HP) && !defined(PRINTSERVER_PROFILE_PIXMA) && !defined(PRINTSERVER_PROFILE_STANDARD) && !defined(PRINTSERVER_PROFILE_THERMAL))
    // Regional model name aliases for Canon CAPT printers whose MDL lists a single variant.
    if (vid == 0x04a9 || contains_ci(mfg, "Canon")) {
        if (contains_ci(mdl, "LBP3010") || contains_ci(mdl, "LBP3018") || contains_ci(mdl, "LBP3050"))
            return &canon_lbp3010_driver;
        if (contains_ci(mdl, "LBP3100") || contains_ci(mdl, "LBP3108") || contains_ci(mdl, "LBP3150"))
            return &canon_lbp3100_driver;
        if (contains_ci(mdl, "LBP6000") || contains_ci(mdl, "LBP6018"))
            return &canon_lbp6000_driver;
        if (contains_ci(mdl, "LBP6020"))
            return &canon_lbp6020_driver;
    }
#endif

#if !defined(PRINTSERVER_PROFILE_HP) && !defined(PRINTSERVER_PROFILE_CANON) && !defined(PRINTSERVER_PROFILE_PIXMA)
    char commands[256];
    device_id_field(device_id, "CMD", "COMMAND SET", commands, sizeof(commands));
#if !defined(PRINTSERVER_PROFILE_THERMAL)
    bool has_pcl3 = false, has_pwg = false;
    for (char *p = commands; p && *p;) {
        char *end = strchr(p, ',');
        if (end)
            *end = 0;
        while (*p == ' ')
            p++;
        size_t n = strlen(p);
        while (n && p[n - 1] == ' ')
            p[--n] = 0;
        if (!strcasecmp(p, "PCL") || !strcasecmp(p, "PCL5") || !strcasecmp(p, "PCL5E") || !strcasecmp(p, "PCL5C") ||
            !strcasecmp(p, "PCL 5") || !strcasecmp(p, "PCL 5E") || !strcasecmp(p, "PCL 5C"))
            return &generic_pcl5_driver;
        if (!strcasecmp(p, "POSTSCRIPT") || !strcasecmp(p, "POSTSCRIPT2") || !strcasecmp(p, "POSTSCRIPT3") ||
            !strcasecmp(p, "PS") || !strcasecmp(p, "PS2") || !strcasecmp(p, "PS3") ||
            !strcasecmp(p, "BR-SCRIPT") || !strcasecmp(p, "BR-SCRIPT2") || !strcasecmp(p, "BR-SCRIPT3") ||
            !strcasecmp(p, "KPDL") || !strcasecmp(p, "KPDL2") || !strcasecmp(p, "KPDL3"))
            return &generic_postscript_driver;
        if (!strcasecmp(p, "PCL3") || !strcasecmp(p, "PCL3GUI") || !strcasecmp(p, "PCL 3") ||
            !strcasecmp(p, "PCL4") || !strcasecmp(p, "PCL 4"))
            has_pcl3 = true;
        if (!strcasecmp(p, "PWG") || !strcasecmp(p, "PWG-RASTER") || !strcasecmp(p, "PWGRASTER") ||
            !strcasecmp(p, "URF"))
            has_pwg = true;
        if (!strcasecmp(p, "ESCP") || !strcasecmp(p, "ESC/P") || !strcasecmp(p, "ESCP2") ||
            !strcasecmp(p, "ESC/P2") || !strcasecmp(p, "ESCPL2"))
            return &epson_escp24_driver;
        p = end ? end + 1 : NULL;
    }
    if (has_pcl3)
        return &generic_pcl3_driver;
    if (has_pwg)
        return &generic_pwg_driver;
    // Epson 24-pin dot-matrix invoice printers (LQ-310, LQ-300+II, LQ-350, LQ-590, LQ-630, LQ-680, LQ-2190)
    if ((vid == 0x04b8 || contains_ci(mfg, "Epson")) &&
        (contains_ci(mdl, "LQ-") || contains_ci(mdl, "LQ3") || contains_ci(mdl, "LQ5") ||
         contains_ci(mdl, "LQ6") || contains_ci(mdl, "LQ2")))
        return &epson_escp24_driver;
    // Brother monochrome laser GDI printers (brlaser). Exclude QL/PT/PJ/TD/RJ label/mobile series.
    if ((vid == 0x04f9 || contains_ci(mfg, "Brother")) &&
        !contains_ci(mdl, "QL-") && !contains_ci(mdl, "PT-") &&
        !contains_ci(mdl, "PJ-") && !contains_ci(mdl, "TD-") && !contains_ci(mdl, "RJ-")) {
        if (contains_ci(mdl, "HL-111") || contains_ci(mdl, "HL-11"))
            return &brother_hl_1110_driver;
        if (contains_ci(mdl, "HL-120") || contains_ci(mdl, "HL-121"))
            return &brother_hl_1200_driver;
        if (contains_ci(mdl, "HL-20") || contains_ci(mdl, "HL-21") || contains_ci(mdl, "HL-22"))
            return &brother_hl_2130_driver;
        if (contains_ci(mdl, "HL-L23") || contains_ci(mdl, "HL-L22") || contains_ci(mdl, "HL-L24"))
            return &brother_hl_l2300d_driver;
        if (contains_ci(mdl, "DCP-15") || contains_ci(mdl, "DCP-16") ||
            contains_ci(mdl, "DCP-70") || contains_ci(mdl, "DCP-705") || contains_ci(mdl, "DCP-706"))
            return &brother_dcp_1510_driver;
        if (contains_ci(mdl, "DCP-L25") || contains_ci(mdl, "DCP-L26") || contains_ci(mdl, "DCP-B75"))
            return &brother_dcp_l2520d_driver;
        if (contains_ci(mdl, "MFC-73") || contains_ci(mdl, "MFC-74") || contains_ci(mdl, "MFC-78") ||
            contains_ci(mdl, "MFC-L27") || contains_ci(mdl, "MFC-L26") || contains_ci(mdl, "MFC-B77"))
            return &brother_mfc_l2700d_driver;
        if (contains_ci(mdl, "HL-") || contains_ci(mdl, "DCP-") || contains_ci(mdl, "MFC-") ||
            contains_ci(mdl, "FAX-"))
            return &brother_brlaser_driver;
    }
#endif
#if !defined(PRINTSERVER_PROFILE_STANDARD)
    // Brother QL label printers (VID 0x04f9 + MDL "QL-...")
    if ((vid == 0x04f9 || contains_ci(mfg, "Brother")) && contains_ci(mdl, "QL-"))
        return &thermal_brother_ql_driver;
    // Godex EZPL label printers (VID 0x195f or MFG/CMD Godex/EZPL)
    if (vid == 0x195f || contains_ci(mfg, "Godex") || contains_ci(device_id, "EZPL"))
        return &thermal_ezpl_driver;
    // Zebra / Eltron EPL2 legacy desktop printers
    if (contains_ci(device_id, "EPL2") || contains_ci(mdl, "LP2844") || contains_ci(mdl, "TLP2844") ||
        contains_ci(mdl, "LP 2844") || contains_ci(mdl, "TLP 2844") || contains_ci(mdl, "LP2824"))
        return &thermal_epl2_driver;
    // CPCL mobile / label printers
    if (contains_ci(device_id, "CPCL") || contains_ci(mdl, "QLn") || contains_ci(mdl, "ZQ") ||
        contains_ci(mdl, "RW 420") || contains_ci(mdl, "SPP-R") || contains_ci(mdl, "HM-A300"))
        return &thermal_cpcl_driver;
    // Zebra ZPL / ZPL II (VID 0x0a5f or CMD:ZPL / Zebra ZD/GK/GX/GC/ZT / Honeywell PC42)
    if (vid == 0x0a5f || contains_ci(device_id, "ZPL") || contains_ci(mfg, "Zebra") ||
        contains_ci(mfg, "ZTC") || contains_ci(mdl, "ZD2") || contains_ci(mdl, "ZD4") ||
        contains_ci(mdl, "ZD6") || contains_ci(mdl, "GK420") || contains_ci(mdl, "GX420") ||
        contains_ci(mdl, "GC420") || contains_ci(mdl, "ZT2") || contains_ci(mdl, "ZT4") ||
        contains_ci(mdl, "PC42"))
        return &thermal_zpl_driver;
    // TSPL / TSPL2 thermal label printers (Xprinter, Gprinter, HPRT, TSC, Rongta, Birch, Gainscha)
    if (contains_ci(device_id, "TSPL") || contains_ci(mdl, "XP-420") || contains_ci(mdl, "XP-470") ||
        contains_ci(mdl, "XP-490") || contains_ci(mdl, "XP-350") || contains_ci(mdl, "XP-365") ||
        contains_ci(mdl, "DT425") || contains_ci(mdl, "GP-1324") || contains_ci(mdl, "GP-1924") ||
        contains_ci(mdl, "N41") || contains_ci(mdl, "D45") || contains_ci(mdl, "RP400") ||
        contains_ci(mdl, "RP410") || contains_ci(mdl, "RP420") || contains_ci(mfg, "TSC") ||
        contains_ci(mfg, "HPRT") || contains_ci(mfg, "Gainscha"))
        return &thermal_tspl_driver;
    // ESC/POS 58mm thermal receipt printers
    if (contains_ci(mdl, "XP-58") || contains_ci(mdl, "POS-58") || contains_ci(mdl, "RP58") ||
        contains_ci(mdl, "58mm"))
        return &thermal_escpos_58_driver;
    // ESC/POS 80mm thermal receipt printers
    if (contains_ci(device_id, "ESCPOS") || contains_ci(device_id, "ESC/POS") || contains_ci(mdl, "XP-80") ||
        contains_ci(mdl, "XP-Q800") || contains_ci(mdl, "XP-N160") || contains_ci(mdl, "XP-K200") ||
        contains_ci(mdl, "TM-T82") || contains_ci(mdl, "TM-T88") || contains_ci(mdl, "RP80") ||
        contains_ci(mdl, "POS-80") || contains_ci(mdl, "SRP-330") || contains_ci(mdl, "SRP-350") ||
        contains_ci(mdl, "80mm"))
        return &thermal_escpos_80_driver;
#if defined(PRINTSERVER_PROFILE_THERMAL)
    // Dedicated thermal profile falls back to TSPL for generic USB label printers
    // whose OEM firmware omits an IEEE 1284 CMD string.
    if (vid || (device_id && device_id[0]))
        return &thermal_tspl_driver;
#endif
#endif
#endif
    return NULL;
}
