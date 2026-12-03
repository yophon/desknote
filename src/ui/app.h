// 程序共用的声明：程序主体、便签窗口、绘图资源、对话框、同步
#pragma once
#include "rt.h"
#include "version.h"
#include "store.h"
#include "links.h"
#include "window.h"
#include "gfx.h"

namespace Ui { struct Menu; }

// 项目和 gopan 的链接（设置页「关于」里打开）；gopan 网页也是同步的默认服务器
#define URL_DESKNOTE_REPO L"https://github.com/yophon/desknote"
#define URL_GOPAN_REPO    L"https://github.com/yophon/gopan"
#define URL_GOPAN_WEB     L"https://drive.979687.xyz"

// ---------------------------------------------------------------------
// 便签窗口
// ---------------------------------------------------------------------
struct UndoStep
{
    Str state;
    Vec<TrashEntry*> trashed;
};

// chipLeft：提醒标签左边，0 = 没有；imgLeft..imgBottom：条目里的图（imgRight = 0 没有图），和 top / bottom 一样含滚动
// boxLeft：勾选框左边（按层级缩进过）；chevLeft / chevW：折叠箭头（0 = 不是父项）；badgeLeft..badgeRight：收起时的子项计数；
// linkLeft：索引条目的链接图标；textW：文字排版用的宽度
struct RowInfo
{
    int index;
    float top, bottom, textLeft, chipLeft, imgLeft, imgTop, imgRight, imgBottom;
    float boxLeft, chevLeft, chevW, badgeLeft, badgeRight, linkLeft, textW;
};

class NoteWin : public WinHandler
{
public:
    NoteData* d;
    Window* win = nullptr;            // 隐藏着的便签没有窗口
    bool deleted = false;
    bool tempShown = false;           // 隐藏的便签因为提醒被临时显示出来，结束「提到最前」时收回去

    explicit NoteWin(NoteData* data);
    ~NoteWin();
    void Create();
    void Destroy();

    // 供程序主体调用
    void Render();
    void BeginEdit(int index);
    void CommitEdit(bool save);
    bool Editing() const { return editIndex != NotEditing; }
    void ReloadFrom(NoteData* fresh, bool keepWindow); // 接管 fresh
    void RestoreItem(const NoteItem& it, int index);
    void SaveLayout();
    void Save();
    void BringOnScreen();
    void BeginPeek();
    void EndPeek();
    void Expand();                    // 胶囊（或临时展开着的）变回普通便签
    void Collapse();
    void Open();                      // 胶囊临时展开成便签（悬停时；不存盘），移开再收回胶囊
    bool Opened() const { return opened; }
    void OnRemindersFired();
    void AddItem(const Str& text);    // 末尾加一条（快速添加）
    // 图片（gopan doc/39 八）：存进数据目录 images\ 后在末尾各加一条
    void AddImageFiles(const Vec<Str>& files); // 拖进来、菜单里选的文件；不是图片的跳过
    void PasteImage();                // 剪贴板里的截图 / 图片 / 复制的图片文件
    void AddImageNames(const Vec<Str>& names);
    void Undo();
    void Redo();
    bool CanUndo() const { return undo.n > 0; }
    void ApplyMode();
    void SetMode(WinMode m);
    void SetHidden(bool hidden);      // 便签管理里的显示 / 隐藏
    void ShowTemporarily();
    void Locate();                    // 便签管理里的「定位」：提到最前、描边闪一下
    void ShowSettingsMenu(int sx, int sy, void* owner); // 便签管理里的「设置」；owner：平台的窗口句柄
    void AddStyleItems(Ui::Menu& m);
    float Scale() const;

    // 自测、调界面用
    void DebugCapsuleHover() { Collapse(); Open(); hover = true; hoverBtn = 3; Render(); Wnd::KillTimer(win, 1); } // 悬停胶囊临时展开、鼠标在「固定展开」上
    void DebugMenu(int sub);
    void DebugReminder(int i) { EditReminder(i); }
    static bool debugNoFocus; // 调界面用：进入编辑时不抢前台和键盘焦点（截图时别吃掉用户正在打的字）
    void DebugEdit(int mode)
    {
        debugNoFocus = true;
        // 1：最后一条里选中一段；2：新条目（空的，显示提示）；3：编辑标题
        if (mode == 1) { BeginEdit(d->items.n - 1); anchor = 4; caret = Min(editText.n, 16); EditUpdated(); }
        else if (mode == 2) BeginEdit(d->items.n);
        else if (mode == 3) BeginEdit(TitleIndex);
    }
    void DebugHover(int row, int btn) { hover = true; hoverRow = row; hoverBtn = btn; Render(); }
    void OnMenuLive(int id, float v);
    void TestTypeItem(int index, const wchar_t* text);
    float TestLastImageWidth() const { return rows.n ? rows[rows.n - 1].imgRight - rows[rows.n - 1].imgLeft : 0; } // 最后一条画出来的图多宽
    void TestBeginEdit(int index, const wchar_t* text);
    void TestMenuDelete(int index);
    void TestToggleDone(int index);
    void TestSetRemind(int index, Time t, int repeat = 0);
    bool TestCheckPoint(int index, float* x, float* y); // 第 index 条勾选框的中心（窗口 DIP）
    bool TestDocked() const { return dockL || dockR || dockT || dockB; }
    bool TestCapHidden() const { return capHidden; }
    bool TestNear(PointI p) const;    // p（屏幕坐标）在窗口上或窗口外那一圈余量里（临时展开着时离开不收的范围）
    void TestNoHoverOpen(bool on) { noHoverOpen = on; }
    void TestNested(void (*fn)(void*), void* ctx); // 在这张便签的一层事件处理里跑 fn（像菜单、对话框开着时那样）
    int TestVisibleRows() const { return rows.n; }
    void TestShift(int i, int delta) { ShiftItem(i, delta); }
    void TestToggleFold(int i) { ToggleFold(i); }
    void TestClick(float x, float y) { OnLButtonDown(x, y, false, 0); } // 窗口 DIP
    bool TestRowBox(int index, float* boxLeft, float* chevLeft, float* y) const;
    void TestDrag(int index, float dx, float dy); // 从第 index 条的手柄拖动（DIP）
    void TestOpenLink(int i) { OpenLink(i); }
    void TestLink(int i, NoteWin* t) { LinkItem(i, t); }
    void TestConvert(int i) { ConvertToNote(i); }
    void TestInsert(int at, int level, const wchar_t* text) { BeginInsert(at, level); editText = text; CommitEdit(true); }
    void TestEditKey(int vk, int mods) { EditKey(vk, mods); }
    int TestNewLevel() const { return newLevel; }
    void TestRunCommand(int cmd, int target) { RunCommand(cmd, target); }
    void TestClearDone() { BeginChange(); ClearDone(); EndChange(); }
    void TestMove(int i, int dir) { BeginChange(); MoveItem(i, i + dir); EndChange(); }

    static const int NotEditing = -1, TitleIndex = -2;
    // 窗口事件（window.h）
    void Paint(Window*, Painter*, float, float) override {}
    bool OnEvent(Window* w, const Event& e) override;
    int CursorAt(Window* w, float x, float y) override;
    bool KeepAtBottom(Window* w) override;
    bool KeepSizeOnMove(Window* w, float* width, float* height) override;
    bool MinSize(Window* w, float* width, float* height) override;
    bool WantsIme(Window* w) override { (void)w; return Editing(); }
    bool ActivateOnClick(Window* w) override { (void)w; return !opened; } // 临时展开时点勾选框之类不抢前台（编辑时 BeginEdit 自己激活）

private:
    bool HandleEvent(const Event& e);

    // 编辑
    int editIndex = NotEditing;
    Str editOrig, editText;           // 编辑前 / 正在编辑的文字
    int caret = 0, anchor = 0;        // 光标和选区另一端（UTF-16 位置）
    Str compText;                     // 输入法正在组的字
    int compCursor = 0;
    bool caretOn = true, editSelecting = false;
    float editGoalX = -1, editW = 0;  // 上下移动时保持的列；编辑区宽度
    RectF editBox, caretBox; // 编辑区、光标（DIP，内容坐标）
    struct EditSnap { Str text; int caret, anchor; };
    Vec<EditSnap> editUndo, editRedo; // 编辑中的撤销（提交后整条算一步，进便签的撤销）
    int editLastKind = 0, editLastPos = 0;
    TextLayout* EditLayout(int* dispCaret);
    float EditMeasure(float w, float minH);
    void DrawEditor(Painter* rt, float x, float y, float w, float h, bool centerV);
    int EditHit(float xd, float yd);
    bool InEditBox(float xd, float yd) const;
    int EditStep(int pos, int dir, bool word);
    int EditLineMove(int pos, int what);
    void EditSetCaret(int pos, bool extend);
    void EditReplace(int a, int b, const Str& s, int kind);
    void EditInsert(const Str& s, int kind);
    void EditUndoRedo(bool redoIt);
    void EditCopy(bool cut);
    void EditPaste();
    void EditSelectWord(int pos);
    bool EditKey(int vk, int mods);
    void EditChar(wchar_t c);
    void EditUpdated();
    void UpdateImePos();
    void EditFinishIme(bool cancel);
    void EditContextMenu(int sx, int sy);

    // 布局（上次绘制的结果，用于命中测试；单位 DIP，内容坐标）
    Vec<RowInfo> rows;
    float titleBottom = 0, contentHeight = 0, scrollY = 0;
    RectF toolBtn[3];   // 标题栏右侧：新增、菜单、折叠（悬停时出现）
    int hoverBtn = 0, hoverRow = -1;
    bool hover = false;
    int HitToolbar(float xDip, float yDip) const;
    u64 flashUntil = 0;       // 定位时描边闪烁到什么时候
    bool menuChanged = false;
    int HitRow(float yDip) const;
    int HitEdge(float x, float y) const; // 窗口 DIP；返回哪条边（DragResize 的编号），0 = 不在边上

    // 拖动排序：拖的是一整块（这一条和它的子项），左右拖改层级
    int dragIndex = -1, dragCount = 1, dragLevel0 = 0;
    float dragX0 = 0;
    bool dragChanged = false;
    void BeginReorder(int index, float xDip);
    void OnReorderMove(float xDip, float yDip);
    void EndReorder();

    // 子级（gopan doc/39 九）
    int newLevel = 0;                 // 正在末尾新加的那条缩进几级（Tab / Shift+Tab）
    bool editFresh = false;           // 正在编辑的是「添加子项」插进去的新条目：空着提交就直接去掉
    void BeginInsert(int at, int level);
    bool CanShift(int i, int delta) const;
    void ShiftItem(int i, int delta); // 缩进 / 取消缩进（连子项）
    void ToggleFold(int i);
    void SetDone(int i, bool done);   // 连子项一起勾 / 取消
    void TrashBlock(int i);           // 删掉这一条和它的子项（进回收站）
    void MoveBlock(int s, int count, int to); // 把 [s, s+count) 挪到去掉它以后的第 to 位
    void FitBlockLevel(int s, int count, int want); // 挪到新位置后按前后条目定层级（不把后面的条目变成它的子项）
    void RevealItem(int i);           // 展开 i 的各级父项
    int SiblingBefore(int i) const;   // 上一个同级条目（-1 = 没有）
    int SiblingAfter(int i) const;
    // 索引
    void OpenLink(int i);
    void LinkItem(int i, NoteWin* target); // i == items.n：在末尾加一条
    void UnlinkItem(int i);
    void ConvertToNote(int i);        // 用这一条的文字新建一张便签（子项带过去），这一条换成指向它的链接

    // 撤销
    Vec<UndoStep*> undo, redo;
    UndoStep* pending = nullptr;
    int changeDepth = 0;
    NoteData* pendingReload = nullptr;
    void BeginChange();
    void EndChange();
    void ClearUndo();
    void ApplyState(const Str& json);
    void ApplyExternal(NoteData* fresh);
    void TrashItemAt(int i);
    void ClearDone();
    void MoveItem(int from, int to);

    // 鼠标、菜单
    void OnLButtonDown(float x, float y, bool dbl, int mods); // 窗口 DIP
    void OnContextMenu(int x, int y);
    void RunCommand(int cmd, int target);
    bool TryOpenLink(float x, float y); // 窗口 DIP
    void EditReminder(int index);
    void PickColor(bool background);

    // 窗口模式、置顶
    bool peeking = false;
    void SendToBottom();
    void RestorePosition();
    void PlaceDefault();
    RectI WorkAreaPx() const;

    // 胶囊
    bool capHidden = false, sliding = false;
    int dockedX = 0, dockedY = 0;
    bool dockL = false, dockR = false, dockT = false, dockB = false;
    int slideFromX = 0, slideFromY = 0, slideToX = 0, slideToY = 0;
    u64 slideStart = 0;
    bool noHoverOpen = false;         // 刚点了「折叠成胶囊」，鼠标还在胶囊上：移开前悬停不展开
    bool Capsule() const { return d->collapsed && !opened; } // 现在画成胶囊
    void EnterCollapsed();
    void SnapCapsule();
    void ScheduleCapsuleHide(int ms = 700);
    void OnHideTimer();
    void TuckCapsule();               // 贴边的胶囊缩进屏幕边里
    bool OtherScreenAt(int x, int y) const;
    void SlideTo(int x, int y);
    void ResizeTo(int w, int h);
    // 临时展开：收回时胶囊回到 anchorX / anchorY（alignR / alignB：那是胶囊的右 / 下边，否则是左 / 上边）
    bool opened = false;
    bool alignR = false, alignB = false;
    int anchorX = 0, anchorY = 0, capW = 0, capH = 0;
    RectI openRect = {};              // 展开后（或上次拖完）窗口在哪：拖过才重新定收回的位置
    void* prevForeground = nullptr;   // 展开前的前台窗口：收回时便签还在前台就还给它
    void PlaceNear(const RectI& c, bool right, bool bottom); // 便签展开在胶囊 c 处：贴右 / 下边的朝屏幕里面展开，不跑出屏幕
    void Reanchor();
    void RequestClose();              // 稍后看一眼该不该收（手上的活刚做完时调）
    void CheckClose();
    void CloseOpened();
    bool InNestedLoop() const;

};

// ---------------------------------------------------------------------
// 同步到 gopan
// ---------------------------------------------------------------------
class Syncer;
Syncer* SyncCreate();
void SyncStart(Syncer* s);
void SyncNow(Syncer* s);
void SyncTouch(Syncer* s);
void SyncOnDone(Syncer* s, void* plan);
void SyncTick(Syncer* s);
const Str& SyncStatus(Syncer* s);
bool SyncFailed(Syncer* s);
Str SyncNormFolder(const Str& f);
bool SyncBusy(Syncer* s);
bool SyncLiveConnected(); // 实时推送连着没有

// ---------------------------------------------------------------------
// 程序主体
// ---------------------------------------------------------------------
struct App
{
    Vec<NoteWin*> notes;
    Vec<TrashEntry*> trash;
    Settings settings;
    bool isDefaultDir = true;
    bool silent = false;
    bool exiting = false;
    bool peeking = false;
    Window* trashWnd = nullptr;
    Window* manageWnd = nullptr;
    Window* settingsWnd = nullptr;
    Window* quickWnd = nullptr;
    NoteWin* balloonNote = nullptr;
    Syncer* sync = nullptr;

    void Start();
    NoteWin* OpenWindow(NoteData* n);
    void CreateNote(NoteWin* from);
    NoteWin* CreateNoteWith(NoteWin* from, const Str& title, const Vec<NoteItem>& items); // 转成便签：外观照 from，不进入编辑
    bool OpenLinked(NoteWin* from, const Str& id); // 索引条目点开：提到最前闪一下，胶囊展开，隐藏的临时显示；找不到返回 false
    void RefreshLinks();
    bool loading = false;             // 启动时正在一张张打开便签
    void DeleteNote(NoteWin* w, bool confirm);
    TrashEntry* TrashItem(NoteData* note, int index, const NoteItem& item);
    void Untrash(const Vec<TrashEntry*>& list);
    void Retrash(const Vec<TrashEntry*>& list);
    void Restore(TrashEntry* e);
    void Purge(TrashEntry* e);
    void EmptyTrash();
    void SaveTrash();
    NoteWin* Find(const Str& id);
    int IndexOf(NoteWin* w) { return notes.IndexOf(w); }
    void ShowTrash();
    void ShowSettings();
    void ShowManage();
    void TogglePeek();
    void EndPeek();
    void BringAllOnScreen();
    void CheckReminders();
    void ShowNotice(const Str& title, const Str& text, NoteWin* w);
    void OnNoteSaved();
    void OpenSyncedNote(NoteData* n);
    void CreateNoteFromContent(const Str& json, const wchar_t* suffix);
    enum { HotkeyPeek = 1, HotkeyQuickAdd = 2 };
    const wchar_t* ApplyHotkey(int id); // 按设置（重新）注册；nullptr = 成功或没启用
    void ApplyHotkeys();
    void PauseHotkey(int id);           // 录新快捷键时先放开旧的
    void OnHotkey(int id);
    // 快速添加：快捷键弹小输入框，加到选定的便签（没选或找不到就用第一张）
    void ShowQuickAdd();
    NoteWin* QuickAddTarget();
    bool QuickAdd(const Str& text);
    // 新版本：启动 1 分钟后、之后每天最多问一次 GitHub；有新版提醒一次（同一个版本只一次），设置页也显示
    Str updateCheckUrl;
    Str updateVersion, updateUrl;     // 有新版时
    bool updateBusy = false;
    Str noticeUrl;                    // 点通知打开的网址（新版提醒）；空 = 点了打开 balloonNote
    void CheckUpdate();
    void OnUpdateResult(bool ok, const Str& tag, const Str& url);
    void CheckFileChanges();
    void Exit();

    // 系统外壳（shell.h）交过来的事
    enum { TimerReminders = 1, TimerGfx = 2, TimerBackup = 3, TimerFiles = 4, TimerSync = 5, TimerRemote = 6, TimerUpdate = 7 };
    void OnTimer(int id);
    void OnTrayClick() { TogglePeek(); }
    void OnTrayMenu(int sx, int sy);
    void OnNoticeClicked();
    void OnFolderChanged();
    void OnRemoteChange();
    void TrayMenu(int sx, int sy);
};
extern App* g_app;

// 对话框（dialogs.cpp）
Window* ManageWindowCreate();
void ManageWindowRefresh(Window* w);
Window* TrashWindowCreate();
void TrashWindowRefresh(Window* w);
Window* SettingsWindowCreate();
Window* QuickAddWindowCreate();
void QuickAddWindowFocus(Window* w);
void SettingsWindowSyncStatus(Window* w);
int ReminderDialog(void* owner, const Str& itemText, bool hasCurrent, Time current, int* repeat, Time* result); // 0 取消，1 设定，2 移除；repeat 进出都是 Repeat*
bool HotkeyParse(const Str& s, int* mods, int* vk); // 修饰键是 Mod*，按键是 Key*
Str HotkeyFormat(int mods, int vk);


// 自测（selftest.cpp）
void SelfTestRun(const Str& phase, const Str& outFile, const Str& server, const Str& key);
void MemDiagRun(const Str& outFile);
