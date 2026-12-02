// 数据：便签（每张一个 json）、回收站、全局设置、每日备份。格式和 WPF 版相同，两边可以互相读写
#pragma once
#include "rt.h"
#include "json.h"

enum WinMode { ModeDesktop = 0, ModeTopmost = 1, ModeNormal = 2 };

const u32 DefaultTextColor = 0xA9B1B7; // 0xRRGGBB
const u32 DefaultBgColor = 0x34424D;

enum { RepeatNone = 0, RepeatDaily = 1, RepeatWeekdays = 2, RepeatWeekly = 3 }; // 不重复 / 每天 / 工作日（周一到周五）/ 每周
Time NextRepeat(Time t, int repeat, Time after); // t 之后、晚于 after 的下一次（时刻不变）

struct NoteItem
{
    Str text;
    bool done = false;
    bool hasRemind = false;
    Time remind = 0;
    bool reminded = false;
    int repeat = RepeatNone;          // 重复的提醒：到点后顺延到下一次（不变红）
    Str image;                        // 图片：数据目录 images\ 里的文件名（内容 SHA-256 前 16 位 + 扩展名）；有图时文字可以为空
    // 子级和索引（gopan doc/39 九）：条目还是平铺的一列，level 表示缩进几级，后面紧跟着的更深的条目就是它的子项
    int level = 0;                    // 0..MaxLevel
    bool fold = false;                // 子项收起来（只对有子项的条目有意义）
    Str note;                         // 索引：点开别的便签（便签 id）；text 存建链接时那张便签的标题，旧版本只当普通文字显示
    Str extra;                        // 不认识的字段（以后的版本加的）：原样留着，写回时带上（JSON 对象）
    bool Blank() const { return !text.Trim().n && !image.n && !note.n; } // 什么都没有（编辑中的新条目）：不写进文件
    JVal* ToJson() const;
    static bool From(JVal* v, NoteItem* out);
};

const int MaxLevel = 2; // 最多三级

// 条目 i 的子项到哪为止：返回 i 后面第一条不比它深的位置（没有子项时是 i + 1）
int SubtreeEnd(const Vec<NoteItem>& items, int i);
inline bool HasChildren(const Vec<NoteItem>& items, int i) { return SubtreeEnd(items, i) > i + 1; }
// 整理层级：第一条是 0 级，每条最多比前一条深一级、不超过 MaxLevel；没有子项的去掉 fold
void NormalizeItems(Vec<NoteItem>& items);
bool ValidNoteId(const Str& id);

struct NoteData
{
    Str id;
    Str title = L"ToDo";
    Vec<NoteItem> items;
    double opacity = 0.85, fontSize = 14.5;
    int fontWeight = 400;
    u32 textColor = DefaultTextColor, bgColor = DefaultBgColor;
    bool shadow = false, checkboxes = false;
    WinMode mode = ModeDesktop;
    bool collapsed = false;
    bool hidden = false;              // 在这台电脑上隐藏（存在 window 段，不同步）
    bool hasPos = false;
    double x = 0, y = 0;              // 物理像素
    double width = 340, height = 420; // DIP
    Str extra;                        // 顶层不认识的字段：原样留着（JSON 对象）

    static Str NewId();
    NoteData* CloneStyle() const;
    JVal* ToJson() const;
    Str ContentJson() const;          // 不含窗口位置：撤销、同步用
    void CopyContentFrom(const NoteData& s);
    static NoteData* From(JVal* v, const Str& id);
    static NoteData* FromContentJson(const Str& json, const Str& id);
};

struct TrashEntry
{
    Str kind = L"item";   // item | note
    Time deletedAt = 0;
    Str noteId, noteTitle;
    int index = 0;
    NoteItem item;
    NoteData* note = nullptr; // kind == note 时拥有
    ~TrashEntry() { delete note; }
    JVal* ToJson() const;
    static TrashEntry* From(JVal* v);
};

// 同步默认连的 gopan（和 app.h 里的 URL_GOPAN_WEB 是同一个地址）
static const wchar_t* const DefaultSyncServer = L"https://drive.979687.xyz";

struct Settings
{
    bool hotkeyEnabled = true;
    Str hotkey = L"Ctrl+Alt+N";
    bool quickAddEnabled = true;          // 快速添加：快捷键弹小输入框，加到 quickAddNote
    Str quickAddHotkey = L"Ctrl+Alt+J";
    Str quickAddNote;                     // 便签 id；空或找不到时用第一张
    bool checkUpdates = true;             // 每天问一次 GitHub 有没有新版
    Str updateCheckedAt, updateNotified;  // 上次检查的时间；已经提醒过的版本（同一个版本只提醒一次）
    bool autoStartInit = false;
    bool syncEnabled = false;
    Str syncServer = DefaultSyncServer, syncFolder = L"/DeskNote", syncKey;
    bool hardwareRender = false; // WPF 版的设置，原样保留
};

// 便签图片的文件名：16 位小写十六进制 + .png/.jpg/.gif/.webp/.bmp（同步来的名字也按这个校验，不会拼出别的路径）
bool ValidImageName(const Str& name);
// 按内容起名：SHA-256 前 16 位 + 扩展名（ext 不带点，小写）
Str ImageNameFor(const void* d, int n, const wchar_t* ext);
// 从文件头认图片格式，返回扩展名（png/jpg/gif/webp/bmp），认不出返回 nullptr
const wchar_t* ImageExtOf(const void* d, int n);

namespace Store
{
    extern Str Dir, NotesDir, TrashFile, SettingsFile, BackupsDir, ImagesDir;
    const int KeepBackups = 14;

    void Init(const Str& dir);
    Str NotePath(const Str& id);
    Str ImagePath(const Str& name);          // images\<name>（名字不合法返回空串）
    // 把一张图存进 images\（按内容起名，已有就不再写），返回文件名；不是认得的图片格式返回空串
    Str SaveImage(const void* d, int n);
    void LoadNotes(Vec<NoteData*>& out);
    void SaveNote(const NoteData* n);
    void DeleteNoteFile(const Str& id);
    void Revive(const Str& id);
    bool IsDeleted(const Str& id);
    NoteData* ReadIfChangedExternally(const Str& id); // 不是自己写的改动才返回
    void ForgetWritten(const Str& id);

    void LoadTrash(Vec<TrashEntry*>& out);
    void SaveTrash(const Vec<TrashEntry*>& list);
    Settings LoadSettings();
    void SaveSettings(const Settings& s);
    bool DailyBackup();
}
