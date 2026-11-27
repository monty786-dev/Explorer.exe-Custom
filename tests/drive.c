#include "mock.c"

int SCR_W = 1280, SCR_H = 720;
extern WNDPROC taskbar_dummy;
static HWND desktop_w, settings_w;
static struct taskbar_button entries[4];

/* ----- fake pieces of systray.c ----- */
static LRESULT tray_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) { case WM_ERASEBKGND: case WM_PAINT: case WM_TIMER: case WM_MOUSEMOVE: case WM_MOUSELEAVE: case WM_LBUTTONUP: case WM_RBUTTONUP: return taskbar_modern_proc(h, m, wp, lp); }
    return 0; }
static LRESULT icon_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_PAINT) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); HBRUSH b = CreateSolidBrush(RGB(120 + (int)(WI(h) % 3) * 40, 180, 90)); FillRect(dc, &r, b); EndPaint(h, &ps); }
    return 0; }
static LRESULT desktop_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r);
        HBRUSH b = CreateSolidBrush(shell_color(SHC_DESKTOP)); FillRect(dc, &r, b);
        if (shell_cfg.desktop_icons) {
            static const char *names[6] = { "This PC", "Games", "Mozilla Firefox", "Notes.txt", "Super Game 2", "Project Files" };
            for (int i = 0; i < 6; i++) { RECT ic, ti; WCHAR t[40]; a2w(names[i], t); int top = 14 + (shell_cfg.position ? shell_cfg.height : 0);
                SetRect(&ic, 22, top + i * 88 + 4, 54, top + i * 88 + 36); SetRect(&ti, 6, top + i * 88 + 40, 70, top + i * 88 + 76);
                shell_draw_launcher(dc, &ic, &ti, i == 2 ? (HICON)(size_t)160 : NULL, t, i == 1 ? 2 : i == 3 ? 1 : 0); } }
        EndPaint(h, &ps); }
    return 0; }

static struct taskbar_button *find_entry(HWND b) { struct taskbar_button *e; LIST_FOR_EACH_ENTRY(e, &tray_buttons, struct taskbar_button, entry) if (e->button == b) return e; return NULL; }
static void op_click(HWND b) { struct taskbar_button *e = find_entry(b); if (!e) return; if (!e->hwnd) startpanel_toggle(); else { printf("   [activate window %p]\n", e->hwnd); fgwin = e->hwnd; taskbar_modern_sync(); } }
static void op_ctx(HWND b, LPARAM lp) { printf("   [task button context menu]\n"); }
static const struct taskbar_ops ops = { op_click, op_ctx, NULL, NULL };

static void pump(void) { for (int n = 0; n < 50; n++) { int again = 0; for (int i = 0; i < nwins; i++) if (wins[i].used && wins[i].vis && wins[i].dirty && !wins[i].builtin) { wins[i].dirty = 0; wins[i].proc(HW(i), WM_PAINT, 0, 0); again = 1; } if (!again) break; } }
static void fire(HWND h, UINT_PTR id) { for (int i = 0; i < ntimers; i++) if (timers[i].h == h && timers[i].id == id) { wins[WI(h)].proc(h, WM_TIMER, id, 0); return; } }
static int has_timer(HWND h, UINT_PTR id) { for (int i = 0; i < ntimers; i++) if (timers[i].h == h && timers[i].id == id) return 1; return 0; }
static HWND find_class(const char *cls, HWND parent) { for (int i = 0; i < nwins; i++) if (wins[i].used && weq(wins[i].cls, cls) && (!parent || wins[i].parent == parent)) return HW(i); return NULL; }

/* ----- snapshots ----- */
static int dumped[3000];
static void dump_list(FILE *f, int l) {
    if (dumped[l]) return; dumped[l] = 1;
    for (int i = 0; i < nops[l]; i++) if (lists[l][i].t == 'B') dump_list(f, lists[l][i].list);
    fprintf(f, "LIST %d %d\n", l, nops[l]);
    for (int i = 0; i < nops[l]; i++) { Op *o = &lists[l][i];
        switch (o->t) {
            case 'F': fprintf(f, "F %d %d %d %d %u\n", o->a, o->b, o->c, o->d, o->c1); break;
            case 'R': fprintf(f, "R %d %d %d %d %d %u %u\n", o->a, o->b, o->c, o->d, o->e, o->c1, o->c2); break;
            case 'E': fprintf(f, "E %d %d %d %d %u %u\n", o->a, o->b, o->c, o->d, o->c1, o->c2); break;
            case 'T': fprintf(f, "T %d %d %d %d %d %u %d %d|%s\n", o->a, o->b, o->c, o->d, o->flags, o->c1, o->px, o->bold, o->text); break;
            case 'B': fprintf(f, "B %d %d %d %d %d\n", o->a, o->b, o->c, o->d, o->list); break;
            case 'I': fprintf(f, "I %d %d %d %d %d\n", o->a, o->b, o->c, o->d, o->e); break; } }
    fprintf(f, "ENDLIST\n"); }
static void tx(int l, int x, int y, int w, int h, const char *t, unsigned col, int px, int fl) { Op *o = push(l, 'T'); o->a = x; o->b = y; o->c = w; o->d = h; o->flags = fl; o->c1 = col; o->px = px; strncpy(o->text, t, 119); }
static int synth(W *w) {       /* stand-in rendering of Windows' built-in controls, for layout checking only */
    int l = new_list(); char t[200]; w2a(w->text, t, 200); int W_ = w->r.right - w->r.left, H_ = w->r.bottom - w->r.top;
    if (weq(w->cls, "WineShellSettings")) { Op *o = push(l, 'F'); o->a = 0; o->b = 0; o->c = W_; o->d = H_; o->c1 = RGB(240, 240, 240); return l; }
    { Op *bg = push(l, 'F'); bg->a = 0; bg->b = 0; bg->c = W_; bg->d = H_; bg->c1 = weq(w->cls, "EDIT") ? shell_color(SHC_EDIT) : RGB(240, 240, 240); }
    if (weq(w->cls, "STATIC")) tx(l, 0, 0, W_, H_, t, 0, 12, DT_SINGLELINE);
    else if (weq(w->cls, "BUTTON")) { int bs = w->style & 0xf;
        if (bs == BS_AUTOCHECKBOX) { Op *o = push(l, 'R'); o->a = 0; o->b = 3; o->c = 13; o->d = 13; o->c1 = RGB(255, 255, 255); o->c2 = RGB(60, 60, 60); if (w->check) tx(l, 0, 1, 15, 15, "x", 0, 12, DT_CENTER | DT_VCENTER | DT_SINGLELINE); tx(l, 20, 0, W_ - 20, H_, t, 0, 12, DT_WORDBREAK); }
        else if (bs == BS_AUTORADIOBUTTON) { Op *o = push(l, 'E'); o->a = 0; o->b = 3; o->c = 13; o->d = 13; o->c1 = RGB(255, 255, 255); o->c2 = RGB(60, 60, 60); if (w->check) { o = push(l, 'E'); o->a = 4; o->b = 7; o->c = 5; o->d = 5; o->c1 = RGB(0, 0, 0); o->c2 = 0xFFFFFFFF; } tx(l, 20, 0, W_ - 20, H_, t, 0, 12, DT_SINGLELINE); }
        else { Op *o = push(l, 'R'); o->a = 0; o->b = 0; o->c = W_ - 1; o->d = H_ - 1; o->e = 6; o->c1 = RGB(225, 225, 225); o->c2 = RGB(120, 120, 120); tx(l, 0, 0, W_, H_, t, 0, 12, DT_CENTER | DT_VCENTER | DT_SINGLELINE); } }
    else if (weq(w->cls, "msctls_trackbar32")) { Op *o = push(l, 'F'); o->a = 4; o->b = H_ / 2 - 1; o->c = W_ - 8; o->d = 3; o->c1 = RGB(190, 190, 190);
        int span = w->hi - w->lo; int px = span ? (w->tpos - w->lo) * (W_ - 20) / span : 0; o = push(l, 'R'); o->a = 4 + px; o->b = H_ / 2 - 9; o->c = 10; o->d = 18; o->e = 4; o->c1 = RGB(0, 120, 215); o->c2 = 0xFFFFFFFF; }
    else if (weq(w->cls, "COMBOBOX")) { Op *o = push(l, 'R'); o->a = 0; o->b = 0; o->c = W_ - 1; o->d = 23; o->c1 = RGB(255, 255, 255); o->c2 = RGB(120, 120, 120); char nm[40]; w2a(shell_accent_name(w->sel), nm, 40); tx(l, 6, 0, W_ - 20, 24, nm, 0, 12, DT_VCENTER | DT_SINGLELINE); tx(l, W_ - 18, 0, 16, 24, "v", 0, 12, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
    else if (weq(w->cls, "SysTabControl32")) { const char *tabs[2] = { "Taskbar", "Appearance" }; Op *o = push(l, 'R'); o->a = 0; o->b = 24; o->c = W_ - 1; o->d = H_ - 25; o->c1 = RGB(255, 255, 255); o->c2 = RGB(170, 170, 170);
        for (int i = 0; i < 2; i++) { o = push(l, 'R'); o->a = 2 + i * 86; o->b = i == w->sel ? 1 : 3; o->c = 84; o->d = i == w->sel ? 25 : 22; o->c1 = i == w->sel ? RGB(255, 255, 255) : RGB(235, 235, 235); o->c2 = RGB(170, 170, 170); tx(l, 2 + i * 86, 3, 84, 22, tabs[i], 0, 12, DT_CENTER | DT_VCENTER | DT_SINGLELINE); } }
    else if (weq(w->cls, "EDIT")) { tx(l, 0, 0, W_, H_, t, 0xFFFFFFFF, 15, DT_VCENTER | DT_SINGLELINE); lists[l][1].c1 = shell_color(SHC_PANEL_TEXT); }
    return l; }
static void snapshot(const char *name) {
    pump(); char fn[100]; snprintf(fn, 100, "snap_%s.txt", name); FILE *f = fopen(fn, "w"); memset(dumped, 0, sizeof dumped);
    fprintf(f, "SNAP %d %d\n", SCR_W, SCR_H);
    for (int i = 0; i < nwins; i++) { W *w = &wins[i]; if (!w->used || !IsWindowVisible(HW(i))) continue;
        int l = w->builtin ? synth(w) : w->surf; if (!w->builtin && !weq(w->cls, "WineShellSettings") && nops[l] == 0) continue; if (weq(w->cls, "WineShellSettings")) l = synth(w);
        int x, y; screen_origin(HW(i), &x, &y); dump_list(f, l); fprintf(f, "WIN %d %d %d %d %d %d\n", x, y, w->r.right - w->r.left, w->r.bottom - w->r.top, w->rgn, l); }
    fclose(f); printf("  snapshot -> %s\n", fn); }

/* ----- helpers for scripted input ----- */
static LPARAM lpxy(int x, int y) { return (LPARAM)(((y & 0xffff) << 16) | (x & 0xffff)); }
static void click_at(HWND h, int x, int y) { W *w = &wins[WI(h)]; w->proc(h, WM_MOUSEMOVE, 0, lpxy(x, y)); w->proc(h, WM_LBUTTONDOWN, 1, lpxy(x, y)); w->proc(h, WM_LBUTTONUP, 0, lpxy(x, y)); pump(); }
static void settings_set(int id, int v) { SendDlgItemMessageW(settings_w, id, BM_SETCHECK, v, 0); }
static void settings_click(int id) { wins[WI(settings_w)].proc(settings_w, WM_COMMAND, (BN_CLICKED << 16) | id, 0); pump(); }
static void settings_slider(int id, int v) { SendDlgItemMessageW(settings_w, id, TBM_SETPOS, 1, v); wins[WI(settings_w)].proc(settings_w, WM_HSCROLL, TB_ENDTRACK, 0); pump(); }
static void dump_order(const char *label) { printf("   %s:", label); struct taskbar_button *e; LIST_FOR_EACH_ENTRY(e, &tray_buttons, struct taskbar_button, entry) { printf(" [%s]", !e->hwnd ? "START" : (char *)app_titles[(size_t)e->hwnd - 0x9001]); } printf("\n"); }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    WNDCLASSW c; memset(&c, 0, sizeof c);
    c.lpszClassName = L"FakeDesktop"; c.lpfnWndProc = desktop_proc; RegisterClassW(&c);
    c.lpszClassName = L"WineTray"; c.lpfnWndProc = tray_proc; RegisterClassW(&c);
    c.lpszClassName = L"FakeIcon"; c.lpfnWndProc = icon_proc; RegisterClassW(&c);
    if (argc > 1) sscanf(argv[1], "%dx%d", &SCR_W, &SCR_H);
    desktop_w = CreateWindowExW(0, L"FakeDesktop", L"d", WS_POPUP | WS_VISIBLE, 0, 0, SCR_W, SCR_H, NULL, NULL, NULL, NULL);

    printf("== boot guard\n");
    BOOL modern = shell_ui_init();
    printf("   first start : modern=%d  BootPending=%u Enabled=%u\n", modern, reg_get_dword_test("BootPending"), reg_get_dword_test("Enabled"));
    BOOL again = shell_ui_init();
    printf("   second start without boot_ok (simulated crash): modern=%d  Enabled now=%u  BootPending=%u\n", again, reg_get_dword_test("Enabled"), reg_get_dword_test("BootPending"));
    reg_set_dword_test("Enabled", 1); reg_set_dword_test("BootPending", 0); shell_config_load(); modern = shell_ui_init();
    printf("   after re-enabling: modern=%d\n", modern);

    printf("== taskbar\n");
    tray_hwnd = CreateWindowExW(WS_EX_NOACTIVATE, L"WineTray", L"tray", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    printf("   init=%d\n", taskbar_modern_init(tray_hwnd, &ops));
    for (int i = 0; i < 4; i++) { entries[i].hwnd = i ? (HWND)(size_t)(0x9000 + i) : NULL; entries[i].button = taskbar_create_button(tray_hwnd, entries[i].hwnd, &entries[i]); list_add_tail(&tray_buttons, &entries[i].entry); }
    HWND icons[3]; for (int i = 0; i < 3; i++) icons[i] = CreateWindowExW(0, L"FakeIcon", L"i", WS_CHILD | WS_VISIBLE, 0, 0, 20, 20, tray_hwnd, NULL, NULL, NULL);
    taskbar_modern_show();
    for (int i = 0; i < 3; i++) { POINT p = taskbar_modern_icon_pos(i); SetWindowPos(icons[i], NULL, p.x, p.y, 0, 0, SWP_NOSIZE); }
    snapshot("01_desktop_taskbar");
    printf("   work area after show: %d,%d-%d,%d  (bar height %d)\n", last_workarea.left, last_workarea.top, last_workarea.right, last_workarea.bottom, taskbar_modern_height());
    fire(tray_hwnd, 20);   /* clock tick */
    fire(tray_hwnd, 22);   /* boot guard timer */
    printf("   after the 5s timer: BootPending=%u\n", reg_get_dword_test("BootPending"));

    printf("== task button interactions\n");
    click_at(entries[3].button, 20, 10);   /* click the Notepad button */
    { RECT r; GetWindowRect(entries[3].button, &r); printf("   button 3 at x=%d..%d y=%d..%d\n", r.left, r.right, r.top, r.bottom); }
    /* drag the third app button to the far left (before button 1) */
    dump_order("order before drag");
    { RECT r1, r3; GetWindowRect(entries[1].button, &r1); GetWindowRect(entries[3].button, &r3);
      W *w = &wins[WI(entries[3].button)]; w->proc(entries[3].button, WM_LBUTTONDOWN, 1, lpxy(30, 10));
      cursor.x = r1.left + 6; cursor.y = r1.top + 10; w->proc(entries[3].button, WM_MOUSEMOVE, MK_LBUTTON, lpxy(30 - 120, 10));
      w->proc(entries[3].button, WM_LBUTTONUP, 0, lpxy(30 - 120, 10)); pump(); }
    dump_order("order after drag ");
    snapshot("02_after_drag");

    printf("== show desktop button\n");
    { POINT p; p.x = SCR_W - 4; p.y = 10; wins[WI(tray_hwnd)].proc(tray_hwnd, WM_LBUTTONUP, 0, lpxy(p.x, p.y)); wins[WI(tray_hwnd)].proc(tray_hwnd, WM_LBUTTONUP, 0, lpxy(p.x, p.y)); }

    printf("== start panel\n");
    click_at(entries[0].button, 10, 10);
    HWND panel = find_class("WineStartPanel", NULL);
    for (int i = 0; i < 30 && has_timer(panel, 1); i++) { fire(panel, 1); pump(); }
    snapshot("03_start_panel");
    { HWND edit = find_class("EDIT", panel); SetWindowTextW(edit, L"no"); wins[WI(panel)].proc(panel, WM_COMMAND, (EN_CHANGE << 16) | 100, 0);
      for (int i = 0; i < 30 && has_timer(panel, 1); i++) { fire(panel, 1); pump(); } snapshot("04_start_search"); SetWindowTextW(edit, L""); wins[WI(panel)].proc(panel, WM_COMMAND, (EN_CHANGE << 16) | 100, 0); }
    for (int i = 0; i < 5; i++) wins[WI(panel)].proc(panel, WM_MOUSEWHEEL, (WPARAM)((-120 & 0xffff) << 16), 0);
    for (int i = 0; i < 30 && has_timer(panel, 1); i++) { fire(panel, 1); pump(); }
    snapshot("05_start_scrolled");
    printf("   right-click an app row -> Pin to Start\n"); menu_cmd = 2;
    { W *w = &wins[WI(panel)]; w->proc(panel, WM_RBUTTONUP, 0, lpxy(140, 112)); pump(); { WCHAR pn[7] = {'P','i','n','n','e','d',0}; int pi = rfind(pn); if (pi >= 0) printf("   Pinned value stored (%u bytes)\n", regv[pi].size); else printf("   Pinned value NOT stored\n"); } }
    printf("   click the Notepad tile / rail buttons\n");
    { W *w = &wins[WI(panel)]; int pw = w->r.right - w->r.left, ph = w->r.bottom - w->r.top; (void)pw;
      w->proc(panel, WM_LBUTTONDOWN, 1, lpxy(pw - 70, 100)); w->proc(panel, WM_LBUTTONUP, 0, lpxy(pw - 70, 100));   /* a tile */
      menu_cmd = 1; w = &wins[WI(find_class("WineStartPanel", NULL))];
      if (startpanel_visible()) { w->proc(panel, WM_LBUTTONDOWN, 1, lpxy(20, ph - 24)); w->proc(panel, WM_LBUTTONUP, 0, lpxy(20, ph - 24)); }   /* power button */ }
    printf("   panel visible now: %d\n", startpanel_visible());

    printf("== settings window\n");
    shell_settings_window_open(NULL);
    settings_w = find_class("WineShellSettings", NULL);
    snapshot("06_settings_taskbar");
    { HWND tabs = find_class("SysTabControl32", NULL); wins[WI(tabs)].sel = 1; NMHDR nm; nm.hwndFrom = tabs; nm.idFrom = 100; nm.code = TCN_SELCHANGE; wins[WI(settings_w)].proc(settings_w, WM_NOTIFY, 100, (LPARAM)&nm); }
    snapshot("07_settings_appearance");
    printf("   live changes: height 56, light theme, green accent, taskbar on top\n");
    settings_slider(101, 56); settings_set(118, 1); settings_set(117, 0); settings_click(118);
    SendDlgItemMessageW(settings_w, 119, CB_SETCURSEL, 2, 0); wins[WI(settings_w)].proc(settings_w, WM_COMMAND, (CBN_SELCHANGE << 16) | 119, 0);
    settings_set(104, 1); settings_set(103, 0); settings_click(104);
    pump(); for (int i = 0; i < 3; i++) { POINT p = taskbar_modern_icon_pos(i); SetWindowPos(icons[i], NULL, p.x, p.y, 0, 0, SWP_NOSIZE); }
    printf("   saved: height=%u position=%u dark=%u accent=%u\n", reg_get_dword_test("TaskbarHeight"), reg_get_dword_test("TaskbarPosition"), reg_get_dword_test("Dark"), reg_get_dword_test("Accent"));
    printf("   work area: %d,%d-%d,%d\n", last_workarea.left, last_workarea.top, last_workarea.right, last_workarea.bottom);
    snapshot("08_light_top_large");

    printf("== autohide / reveal bar\n");
    settings_set(105, 1); settings_click(105); pump();
    { HWND rev = find_class("WineTaskReveal", NULL);
      printf("   autohide on: bar visible=%d  reveal visible=%d\n", IsWindowVisible(tray_hwnd), IsWindowVisible(rev));
      cursor.x = 600; cursor.y = 300;
      for (int i = 0; i < 8; i++) fire(tray_hwnd, 21);
      printf("   pointer away for 800ms: bar visible=%d  reveal visible=%d  (reveal thickness %d px, at y=%d)\n", IsWindowVisible(tray_hwnd), IsWindowVisible(rev), wins[WI(rev)].r.bottom - wins[WI(rev)].r.top, wins[WI(rev)].r.top);
      snapshot("09_autohidden");
      cursor.x = 600; cursor.y = 0;      /* top edge (taskbar is on top) */
      for (int i = 0; i < 3; i++) fire(tray_hwnd, 21);
      printf("   pointer at the screen edge for 300ms: bar visible=%d  reveal visible=%d\n", IsWindowVisible(tray_hwnd), IsWindowVisible(rev));
      printf("   work area while autohide: %d,%d-%d,%d\n", last_workarea.left, last_workarea.top, last_workarea.right, last_workarea.bottom); }
    printf("== done\n"); return 0;
}
