#include "brands.h"

#include <stddef.h>

// USB HID key codes
enum { ESC = 0x29, F1 = 0x3A, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, DEL = 0x4C };

const brand_t brands[] = {
    // name       models              BIOS setup    boot menu
    {"NOT SURE", "most PCs",          {DEL, F2},    {F12, F11}},
    {"ASUS",     "motherboards",      {DEL, F2},    {F8}},
    {"ASUS",     "laptops",           {F2},         {ESC}},
    {"MSI",      "all",               {DEL},        {F11}},
    {"GIGABYTE", "and AORUS",         {DEL},        {F12}},
    {"ASROCK",   "all",               {F2, DEL},    {F11}},
    {"DELL",     "and Alienware",     {F2},         {F12}},
    {"HP",       "all",               {F10},        {F9}},
    {"LENOVO",   "ThinkPad/Centre",   {F1},         {F12}},
    {"LENOVO",   "IdeaPad, Legion",   {F2},         {F12}},
    {"ACER",     "all",               {F2, DEL},    {F12}},
    {"BIOSTAR",  "all",               {DEL},        {F9}},
    {"EVGA",     "all",               {DEL},        {F7}},
    {"FRAMEWRK", "Framework",         {F2},         {F12}},
    {"FUJITSU",  "all",               {F2},         {F12}},
    {"INTEL",    "NUC",               {F2},         {F10}},
    {"MINI PC",  "Beelink & others",  {DEL},        {F7, F11}},
    {"SAMSUNG",  "laptops",           {F2},         {F10, F12}},   // no ESC: it would close the menu F10 opens
    {"SUPERMIC", "Supermicro",        {DEL},        {F11}},
    {"TOSHIBA",  "and Dynabook",      {F2},         {F12}},
};
const int brand_count = sizeof brands / sizeof brands[0];

const char *key_name(uint8_t key) {
    static const char *const f[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    if (key >= F1 && key <= F12) return f[key - F1];
    if (key == ESC) return "ESC";
    if (key == DEL) return "DEL";
    return "?";
}
