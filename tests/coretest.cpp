// 核心（src/core）的测试：不碰任何界面，Windows、macOS、Linux 上跑同一套。
// 用法：coretest <临时目录>    输出每项 PASS/FAIL，最后一行 ALL PASSED 或 FAILED n
// Windows：tests\coretest.cmd    Linux / macOS：tests/coretest.sh
#include "rt.h"
#include "json.h"
#include "store.h"
#include "links.h"
#include "syncengine.h"
#include "update.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include "win.h"
#endif

static int g_fail = 0, g_pass = 0;
static void Check(const char* name, bool ok, const Str& detail = Str())
{
    if (ok) g_pass++;
    else g_fail++;
    Bytes d = ToUtf8(detail);
    printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", name, detail.n ? " :: " : "", d.p ? d.p : "");
}

// 用 \u 写的字，免得源文件编码和 wchar_t 宽度影响测试本身
static Str Emoji() { Str s; s.CodePoint(0x1F600); return s; } // 😀
static Str Zh() { Str s; s.CodePoint(0x4F60).CodePoint(0x597D); return s; } // 你好

static void TestStrings()
{
    Str s = Str(L"a") + Zh() + Emoji();
    Bytes b = ToUtf8(s);
    const unsigned char want[] = { 'a', 0xE4, 0xBD, 0xA0, 0xE5, 0xA5, 0xBD, 0xF0, 0x9F, 0x98, 0x80 };
    bool same = b.n == (int)sizeof(want);
    for (int i = 0; same && i < b.n; i++) same = (unsigned char)b.p[i] == want[i];
    Check("UTF-8 编码（中文、emoji）", same);
    Check("UTF-8 解码回来一样", FromUtf8(b.p, b.n) == s);
    const char bom[] = "\xEF\xBB\xBFok";
    Check("去掉 BOM", FromUtf8(bom, 5).Eq(L"ok"));
    const char bad[] = "a\xFF" "b\xE4\xBD";
    Str dec = FromUtf8(bad, 5);
    Check("坏字节换成 U+FFFD", dec.n == 4 && dec[0] == L'a' && (u32)dec[1] == 0xFFFD && dec[2] == L'b' && (u32)dec[3] == 0xFFFD);
    Check("emoji 占的单位数", Emoji().n == (sizeof(wchar_t) == 2 ? 2 : 1));
    Str n;
    n.Num(0.85).Ch(L' ').Num(14.5).Ch(L' ').Int(-42).Ch(L' ').Num(3.0);
    Check("数字格式", n.Eq(L"0.85 14.5 -42 3"), n);
    Check("WCmp", WCmp(L"20240101-1", L"20240102-0") < 0 && WCmp(L"b", L"a") > 0 && WCmp(L"x", L"x") == 0);
    Check("Replace / Trim", Str(L"  a\r\nb  ").Trim().Replace(L"\r\n", L"\n").Eq(L"a\nb"));
}

static void TestJson()
{
    JVal* v = JParse(L"{\"t\":\"\\ud83d\\ude00\\u4f60\",\"n\":[1,2.5,-3e2],\"b\":true,\"z\":null}");
    Check("JSON 解析", v && v->t == JObj);
    if (!v) return;
    Check("\\u 代理对拼成 emoji", v->Str_(L"t", L"") == Emoji() + Str(L"\x4F60"));
    JVal* arr = v->Get(L"n");
    Check("数组和数字", arr && arr->Count() == 3 && arr->At(1)->num == 2.5 && arr->At(2)->num == -300);
    Str w = JWrite(v);
    JVal* back = JParse(w);
    Check("写出再读回一样", back && JWrite(back) == w);
    delete back;
    delete v;
    JVal* o = JNewObj();
    o->SetStr(L"a", Str(L"x\"y"))->SetNum(L"b", 1);
    Check("写出格式（短对象一行、CRLF）", JWrite(o).Eq(L"{ \"a\": \"x\\\"y\", \"b\": 1 }\r\n"), JWrite(o));
    delete o;
    Check("坏 JSON 返回空", JParse(L"{\"a\":}") == nullptr && JParse(L"[1,2") == nullptr);
}

static void TestTime()
{
    Check("1970-01-01 的编码和 FILETIME 一样", MakeTime(1970, 1, 1, 0, 0, 0) == 116444736000000000LL);
    DateTime d;
    SplitTime(MakeTime(2026, 11, 19, 9, 30, 15), &d);
    Check("拆开（2026-11-19 周四）", d.year == 2026 && d.month == 11 && d.day == 19 && d.hour == 9 && d.minute == 30 && d.second == 15 && d.dayOfWeek == 4);
    SplitTime(MakeTime(2024, 2, 29, 23, 59, 0) + TicksPerMinute, &d);
    Check("闰日跨到 3 月 1 日", d.month == 3 && d.day == 1 && d.hour == 0 && d.minute == 0);
    Check("2 月 30 日顺延到 3 月 2 日", MakeTime(2026, 2, 30, 0, 0, 0) == MakeTime(2026, 3, 2, 0, 0, 0));
    bool ok = true;
    for (int y = 1900; y <= 2200 && ok; y += 7)
        for (int m = 1; m <= 12 && ok; m++)
        {
            Time t = MakeTime(y, m, 28, 13, 5, 0);
            SplitTime(t, &d);
            ok = d.year == y && d.month == m && d.day == 28 && d.hour == 13 && d.minute == 5;
        }
    Check("1900–2200 来回换算", ok);
    Time t;
    Check("解析和格式化", ParseTime(Str(L"2026-11-19 08:05"), &t) && FormatTime(t, false).Eq(L"2026-11-19 08:05") && FormatTime(t, true).Eq(L"2026-11-19 08:05:00"));
    Check("不合法的时间", !ParseTime(Str(L"2026-13-01 00:00"), &t) && !ParseTime(Str(L"hello"), &t));
    Time now = Now(), today = Today();
    Check("现在在今天之内", now >= today && now < today + TicksPerDay);
#ifdef _WIN32
    // 和系统的换算逐天对一遍
    ok = true;
    for (int i = 0; i < 3000 && ok; i++)
    {
        Time x = MakeTime(2000, 1, 1, 0, 0, 0) + (Time)i * 9 * TicksPerDay + (Time)i * 7 * TicksPerMinute;
        SYSTEMTIME st;
        FILETIME ft = { (DWORD)(x & 0xFFFFFFFF), (DWORD)((u64)x >> 32) };
        FileTimeToSystemTime(&ft, &st);
        SYSTEMTIME mine;
        SplitTime(x, &mine);
        ok = st.wYear == mine.wYear && st.wMonth == mine.wMonth && st.wDay == mine.wDay && st.wDayOfWeek == mine.wDayOfWeek
             && st.wHour == mine.wHour && st.wMinute == mine.wMinute;
    }
    Check("和 Windows 的 FileTimeToSystemTime 一致", ok);
#endif
}

static void TestSha()
{
    Check("SHA-256 空串", Sha256Hex(Str()).Eq(L"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    Check("SHA-256 abc", Sha256Hex(Str(L"abc")).Eq(L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    Check("SHA-256 56 字节（补位跨块）", Sha256Hex(Str(L"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")).Eq(L"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    Str big;
    for (int i = 0; i < 1000; i++) big.Ch(L'a');
    Check("SHA-256 1000 个 a", Sha256Hex(big).Eq(L"41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3"));
}

static void TestFiles(const Str& root)
{
    Str dir = PathJoin(root, L"dn-coretest");
    if (DirExists(dir.c())) DeleteTree(dir.c());
    Str deep = PathJoin(PathJoin(PathJoin(dir, L"a"), L"b"), L"c");
    EnsureDir(deep.c());
    Check("逐层建目录", DirExists(deep.c()));
    Str f = PathJoin(deep, (Zh() + L".txt").c());
    Check("写原子文件（中文文件名）", WriteAtomic(f.c(), Zh() + Emoji()) && FileExists(f.c()));
    Check("覆盖写", WriteAtomic(f.c(), Str(L"second")));
    Str back;
    Check("读回来", ReadFileText(f.c(), &back) && back.Eq(L"second"));
    Vec<DirEntry> list;
    ListDir(deep.c(), list);
    Check("列目录（有修改时间）", list.n == 1 && list[0].name == Zh() + L".txt" && !list[0].isDir && list[0].mtime > Today() - TicksPerDay);
    Str g = PathJoin(deep, L"copy.txt");
    Check("复制", CopyFileTo(f.c(), g.c()) && ReadFileText(g.c(), &back) && back.Eq(L"second"));
    Check("改名到已存在的目标会失败", !MoveTo(f.c(), g.c()));
    Check("删整个目录", DeleteTree(dir.c()) && !DirExists(dir.c()));
}

static void TestStore(const Str& root)
{
    Str dir = PathJoin(root, L"dn-coretest-store");
    if (DirExists(dir.c())) DeleteTree(dir.c());
    Store::Init(dir);
    NoteData* n = new NoteData();
    n->id = NoteData::NewId();
    n->title = Str(L"测试") + Emoji();
    NoteItem a; a.text = L"第一条"; n->items.Push(a);
    NoteItem b; b.text = L"带提醒"; b.hasRemind = true; b.remind = MakeTime(2026, 12, 1, 9, 0, 0); n->items.Push(b);
    n->mode = ModeTopmost;
    n->hidden = true;
    Store::SaveNote(n);
    Vec<NoteData*> loaded;
    Store::LoadNotes(loaded);
    bool ok = loaded.n == 1 && loaded[0]->id == n->id && loaded[0]->title == n->title && loaded[0]->items.n == 2
              && loaded[0]->items[1].hasRemind && loaded[0]->items[1].remind == b.remind && loaded[0]->mode == ModeTopmost && loaded[0]->hidden;
    Check("便签存了再读", ok);
    Check("内容 JSON 不含窗口段", n->ContentJson().Find(L"\"window\"") < 0 && n->ContentJson().Find(L"带提醒") >= 0);
    Check("自己写的不算外部改动", Store::ReadIfChangedExternally(n->id) == nullptr);
    Settings s;
    s.hotkey = L"Ctrl+Alt+K";
    s.syncFolder = L"/便签";
    Store::SaveSettings(s);
    Settings s2 = Store::LoadSettings();
    Check("设置存了再读", s2.hotkey.Eq(L"Ctrl+Alt+K") && s2.syncFolder == s.syncFolder && s2.syncServer.Eq(DefaultSyncServer));
    Check("每日备份", Store::DailyBackup() && !Store::DailyBackup());
    Store::DeleteNoteFile(n->id);
    Check("删便签文件", !FileExists(Store::NotePath(n->id).c()));
    for (int i = 0; i < loaded.n; i++) delete loaded[i];
    delete n;
    DeleteTree(dir.c());
}

static void TestRepeat()
{
    Time t = MakeTime(2026, 11, 19, 9, 0, 0); // 周四 9:00
    Time after = MakeTime(2026, 11, 19, 9, 0, 30);
    Check("每天：顺延到明天同一时刻", NextRepeat(t, RepeatDaily, after) == MakeTime(2026, 11, 20, 9, 0, 0));
    Check("每周：顺延到下周四", NextRepeat(t, RepeatWeekly, after) == MakeTime(2026, 11, 26, 9, 0, 0));
    Time fri = MakeTime(2026, 11, 20, 9, 0, 30);
    Check("工作日：周五之后是下周一", NextRepeat(MakeTime(2026, 11, 20, 9, 0, 0), RepeatWeekdays, fri) == MakeTime(2026, 11, 23, 9, 0, 0));
    Check("工作日：周四之后是周五", NextRepeat(t, RepeatWeekdays, after) == MakeTime(2026, 11, 20, 9, 0, 0));
    Time later = MakeTime(2027, 3, 3, 12, 0, 0); // 关机好几个月后（周三中午）
    Check("每天：关机很久后跳到之后的第一次", NextRepeat(t, RepeatDaily, later) == MakeTime(2027, 3, 4, 9, 0, 0));
    Time w = NextRepeat(t, RepeatWeekly, later);
    DateTime d;
    SplitTime(w, &d);
    Check("每周：关机很久后还是周四", d.dayOfWeek == 4 && w > later && w - later <= 7 * TicksPerDay && d.hour == 9);
    Check("不重复：原样", NextRepeat(t, RepeatNone, after) == t);
    NoteItem it;
    it.text = L"x";
    it.hasRemind = true;
    it.remind = t;
    it.repeat = RepeatWeekdays;
    JVal* j = it.ToJson();
    NoteItem back;
    NoteItem::From(j, &back);
    Check("重复写进 json 再读回", back.repeat == RepeatWeekdays && JWrite(j).Find(L"\"repeat\": \"weekdays\"") >= 0);
    delete j;
}

static void TestUpdate()
{
    Check("版本比较", CompareVersions(Str(L"v2.1.0"), Str(L"2.0.0")) > 0 && CompareVersions(Str(L"2.0.10"), Str(L"v2.0.9")) > 0 &&
                         CompareVersions(Str(L"2.0"), Str(L"v2.0.0")) == 0 && CompareVersions(Str(L"1.9.9"), Str(L"2.0.0")) < 0);
    Str tag, url;
    Check("解析发布信息", ParseLatestRelease(Str(L"{\"tag_name\":\"v2.1.0\",\"html_url\":\"https://github.com/yophon/desknote/releases/tag/v2.1.0\",\"draft\":false}"), &tag, &url) &&
                         tag.Eq(L"v2.1.0") && url.StartsWith(L"https://github.com/"));
    Check("坏的发布信息", !ParseLatestRelease(Str(L"{\"message\":\"Not Found\"}"), &tag, &url) && !ParseLatestRelease(Str(L"oops"), &tag, &url));
}

static void TestLinks()
{
    Vec<LinkSpan> l;
    FindLinks(Str(L"看 https://drive.979687.xyz/a?b=1。还有 www.example.com/x）"), l);
    Check("找链接", l.n == 2 && l[0].url.Eq(L"https://drive.979687.xyz/a?b=1") && l[1].url.Eq(L"http://www.example.com/x"));
}

static Str NoteJson(const wchar_t* title, const wchar_t* const* texts, const bool* done, int count)
{
    NoteData n;
    n.id = L"t";
    n.title = title;
    for (int i = 0; i < count; i++) { NoteItem it; it.text = texts[i]; it.done = done[i]; n.items.Push(it); }
    return n.ContentJson();
}

static void TestImages()
{
    Check("图片文件名校验", ValidImageName(Str(L"0123456789abcdef.png")) && ValidImageName(Str(L"0123456789abcdef.webp")) &&
                              !ValidImageName(Str(L"0123456789ABCDEF.png")) && !ValidImageName(Str(L"..\\..\\0123456789a.png")) &&
                              !ValidImageName(Str(L"0123456789abcdef.exe")) && !ValidImageName(Str(L"0123456789abcde.png")) && !ValidImageName(Str()));
    const unsigned char png[] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 1, 2, 3 };
    const wchar_t* ext = ImageExtOf(png, sizeof(png));
    Check("认图片格式", ext && Str(ext).Eq(L"png") && ImageExtOf("hello", 5) == nullptr);
    Check("按内容起名（SHA-256 前 16 位）", ImageNameFor("abc", 3, L"png").Eq(L"ba7816bf8f01cfea.png"), ImageNameFor("abc", 3, L"png"));
    NoteData* n = NoteData::FromContentJson(Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"\",\"image\":\"0123456789abcdef.png\"},{\"text\":\"x\",\"image\":\"../evil.png\"},{\"text\":\"\"}]}"), Str(L"t"));
    Check("只有图的条目留着、空条目丢掉、坏图名不认", n && n->items.n == 2 && n->items[0].image.Eq(L"0123456789abcdef.png") && n->items[1].image.Empty());
    Check("图片写回 json", n && n->ContentJson().Find(L"\"image\": \"0123456789abcdef.png\"") >= 0, n ? n->ContentJson() : Str());
    delete n;
    Str saved = Store::SaveImage(png, sizeof(png));
    Check("存进 images（按内容起名）", saved == ImageNameFor(png, sizeof(png), L"png") && FileExists(Store::ImagePath(saved).c()), saved);
    Check("同一张再存一次名字一样", Store::SaveImage(png, sizeof(png)) == saved);
    Check("不是图片不存", Store::SaveImage("hello", 5).Empty());
    // 合并：两条都只有图（文字都是空的），按图认，不混成一条
    Str base = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"\",\"image\":\"aaaaaaaaaaaaaaaa.png\"}]}");
    Str local = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"\",\"image\":\"aaaaaaaaaaaaaaaa.png\"},{\"text\":\"\",\"image\":\"bbbbbbbbbbbbbbbb.png\"}]}");
    Str remote = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"\",\"done\":true,\"image\":\"aaaaaaaaaaaaaaaa.png\"}]}");
    NoteData* m = NoteData::FromContentJson(SyncMergeNote(base, local, remote, Str(L"t")), Str(L"t"));
    Check("合并：只有图的条目按图认", m && m->items.n == 2 && m->items[0].done && m->items[1].image.Eq(L"bbbbbbbbbbbbbbbb.png"));
    delete m;
}

static void TestMerge()
{
    const wchar_t* ab[] = { L"A", L"B" };
    const wchar_t* abc[] = { L"A", L"B", L"C" };
    const bool no2[] = { false, false }, no3[] = { false, false, false }, aDone[] = { true, false };
    Str base = NoteJson(L"T", ab, no2, 2);
    Str local = NoteJson(L"T", abc, no3, 3);   // 本地加了 C
    Str remote = NoteJson(L"T2", ab, aDone, 2); // 远端勾了 A、改了标题
    Str m = SyncMergeNote(base, local, remote, Str(L"t"));
    NoteData* r = NoteData::FromContentJson(m, Str(L"t"));
    bool ok = r && r->title.Eq(L"T2") && r->items.n == 3 && r->items[0].text.Eq(L"A") && r->items[0].done && r->items[2].text.Eq(L"C");
    Check("三方合并：两边的改动都留下", ok, m);
    delete r;
    Check("规范化目录", SyncNormFolder(Str(L" DeskNote\\sub/ ")).Eq(L"/DeskNote/sub") && SyncNormFolder(Str()).Eq(L"/DeskNote"));
}

// 子级、索引、不认识的字段（gopan doc/39 九）
static void TestTree()
{
    Str json = Str(L"{\"title\":\"T\",\"tags\":[\"x\"],\"items\":["
                   L"{\"text\":\"A\",\"fold\":true},{\"text\":\"A1\",\"level\":1,\"color\":\"red\"},{\"text\":\"A2\",\"level\":2},"
                   L"{\"text\":\"B\",\"level\":0,\"fold\":true},{\"text\":\"L\",\"note\":\"20261201-153045-a1b2c3\"},{\"text\":\"X\",\"note\":\"../evil\"}]}");
    NoteData* n = NoteData::FromContentJson(json, Str(L"t"));
    bool ok = n && n->items.n == 6 && n->items[0].fold && n->items[1].level == 1 && n->items[2].level == 2 && n->items[3].level == 0;
    Check("层级、收起读进来", ok);
    Check("没有子项的去掉 fold", n && !n->items[3].fold);
    Check("链接的便签 id 读进来，坏 id 不认", n && n->items[4].note.Eq(L"20261201-153045-a1b2c3") && n->items[5].note.Empty());
    Check("子项范围", n && SubtreeEnd(n->items, 0) == 3 && SubtreeEnd(n->items, 1) == 3 && SubtreeEnd(n->items, 3) == 4 && HasChildren(n->items, 1) && !HasChildren(n->items, 2));
    Str out = n ? n->ContentJson() : Str();
    Check("写回：层级、收起、链接、不认识的字段都在", out.Find(L"\"level\": 1") >= 0 && out.Find(L"\"fold\": true") >= 0 && out.Find(L"\"note\": \"20261201-153045-a1b2c3\"") >= 0 &&
                                                   out.Find(L"\"color\": \"red\"") >= 0 && out.Find(L"\"tags\"") >= 0, out);
    NoteData* n2 = NoteData::FromContentJson(out, Str(L"t"));
    Check("写回再读一样（不会每次同步都变）", n2 && n2->ContentJson() == out);
    delete n2;
    Check("没有层级的条目不写 level（老便签内容不变）", out.Find(L"\"level\": 0") < 0);
    delete n;

    n = NoteData::FromContentJson(Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"A\",\"level\":2},{\"text\":\"B\",\"level\":2},{\"text\":\"C\",\"level\":9},{\"text\":\"D\",\"level\":-1}]}"), Str(L"t"));
    Check("整理层级：第一条 0 级、每条最多深一级、最深三级", n && n->items[0].level == 0 && n->items[1].level == 1 && n->items[2].level == 2 && n->items[3].level == 0,
          n ? n->ContentJson() : Str());
    delete n;

    NoteData e;
    e.id = L"t";
    NoteItem blank; blank.level = 1; e.items.Push(blank);
    NoteItem a; a.text = L"A"; e.items.Push(a);
    Check("空条目（编辑中的新条目）不写进文件", e.ContentJson().Find(L"\"level\"") < 0);

    // 合并：远端缩进了一条、本地加了一条 → 都留下；两条链接标题一样（都叫 ToDo）但指向不同便签 → 不混成一条
    Str base = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"A\"},{\"text\":\"B\"}]}");
    Str local = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"A\"},{\"text\":\"B\"},{\"text\":\"ToDo\",\"note\":\"n1\"}]}");
    Str remote = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"A\"},{\"text\":\"B\",\"level\":1},{\"text\":\"ToDo\",\"note\":\"n2\"}]}");
    NoteData* m = NoteData::FromContentJson(SyncMergeNote(base, local, remote, Str(L"t")), Str(L"t"));
    Check("合并：远端改的层级留下", m && m->items.n >= 2 && m->items[1].text.Eq(L"B") && m->items[1].level == 1, m ? m->ContentJson() : Str());
    int links = 0;
    for (int i = 0; m && i < m->items.n; i++) if (m->items[i].note.n) links++;
    Check("合并：标题一样、指向不同便签的两条链接都在", links == 2, m ? m->ContentJson() : Str());
    delete m;
    // 远端在父项下加了子项：插在父项后面（按远端的前一条定位）
    base = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"P\"},{\"text\":\"Q\"}]}");
    local = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"P\"},{\"text\":\"Q\",\"done\":true}]}");
    remote = Str(L"{\"title\":\"T\",\"items\":[{\"text\":\"P\"},{\"text\":\"P1\",\"level\":1},{\"text\":\"Q\"}]}");
    m = NoteData::FromContentJson(SyncMergeNote(base, local, remote, Str(L"t")), Str(L"t"));
    Check("合并：远端加的子项落在父项下面", m && m->items.n == 3 && m->items[1].text.Eq(L"P1") && m->items[1].level == 1 && m->items[2].done, m ? m->ContentJson() : Str());
    delete m;
}

int main(int argc, char** argv)
{
    if (argc < 2) { printf("用法：coretest <临时目录>\n"); return 2; }
    Str root = FromUtf8(argv[1], (int)strlen(argv[1]));
    TestStrings();
    TestJson();
    TestTime();
    TestSha();
    TestFiles(root);
    TestStore(root);
    TestLinks();
    TestRepeat();
    TestUpdate();
    TestMerge();
    TestImages();
    TestTree();
    if (g_fail) printf("FAILED %d\n", g_fail);
    else printf("ALL PASSED %d\n", g_pass);
    return g_fail ? 1 : 0;
}
