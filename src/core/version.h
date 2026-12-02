#pragma once
// 版本号只改下面三个数；APP_VERSION 字符串和 exe 文件属性里的版本（DeskNote.rc）都从这里来
#define APP_VERSION_MAJOR 2
#define APP_VERSION_MINOR 3
#define APP_VERSION_PATCH 0

#define APP_VERSION_STR_(a, b, c) #a "." #b "." #c
#define APP_VERSION_STR(a, b, c) APP_VERSION_STR_(a, b, c)
#define APP_VERSION_A APP_VERSION_STR(APP_VERSION_MAJOR, APP_VERSION_MINOR, APP_VERSION_PATCH)
#define APP_VERSION L"" APP_VERSION_A
