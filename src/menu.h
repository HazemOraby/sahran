// Dark menus drawn to match the window. They are still real Windows menus, so the keyboard and screen edges work as usual.
// Included by main.cpp after its drawing helpers.
#pragma once
#include <deque>

enum Glyph { G_NONE, G_EYE, G_DOWNLOAD, G_AGENT, G_PULSE, G_WINDOW, G_CLOCK, G_LINK, G_MOON, G_SLEEP, G_POWER, G_SCREEN, G_LANG, G_LIST, G_QUIT };
struct Entry { std::wstring title, sub; Glyph glyph; HICON icon; bool checked, popup, line, dim; };
static std::deque<Entry> g_entries;                    // Windows keeps pointers to these while a menu is open
static const float M_PADX = 12, M_ICON = 20, M_GAP = 12, M_TAIL = 30, M_MAXW = 330;

static void menuAdd(HMENU m, UINT id, const wchar_t* title, Glyph glyph, bool checked = false, const wchar_t* sub = L"", HMENU popup = nullptr, HICON icon = nullptr, bool dim = false) {
    g_entries.push_back({ title, sub, glyph, icon, checked, popup != nullptr, false, dim });
    AppendMenuW(m, MF_OWNERDRAW | (popup ? MF_POPUP : 0) | (dim ? MF_GRAYED : 0), popup ? (UINT_PTR)popup : id, (LPCWSTR)&g_entries.back());
}
static void menuLine(HMENU m) {
    g_entries.push_back({ L"", L"", G_NONE, nullptr, false, false, true, false });
    AppendMenuW(m, MF_OWNERDRAW | MF_SEPARATOR, 0, (LPCWSTR)&g_entries.back());
}
static void menuPaintBack(HMENU m) {
    static HBRUSH back = CreateSolidBrush(PANEL.ToCOLORREF()); MENUINFO i = { sizeof i }; i.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS; i.hbrBack = back; SetMenuInfo(m, &i);
}
static void menuClear() { for (auto& e : g_entries) if (e.icon) DestroyIcon(e.icon); g_entries.clear(); }

static float textWidth(const std::wstring& s, float px, bool bold = false) {
    HDC dc = GetDC(nullptr); HFONT f = CreateFontW(-(int)(S(px) + .5f), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    HGDIOBJ o = SelectObject(dc, f); SIZE z = {}; GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &z); SelectObject(dc, o); DeleteObject(f); ReleaseDC(nullptr, dc); return z.cx / g_scale;
}
static void menuMeasure(MEASUREITEMSTRUCT* m) {
    auto* e = (Entry*)m->itemData; float w = 40, h = 11;
    if (!e->line) { w = min(M_MAXW, M_PADX + M_ICON + M_GAP + max(textWidth(e->title, 14.5f), textWidth(e->sub, 12)) + M_TAIL); h = e->sub.empty() ? 36.f : 50.f; }
    m->itemWidth = (UINT)S(w); m->itemHeight = (UINT)S(h);
}

// Line icons on a 20 x 20 grid
static void glyph(Graphics& g, Glyph k, float x, float y, Color c) {
    Pen p(c, S(1.6f)); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); p.SetLineJoin(LineJoinRound);
    auto line = [&](std::initializer_list<float> v) { std::vector<PointF> q; for (auto i = v.begin(); i != v.end(); i += 2) q.push_back(PointF(S(x + i[0]), S(y + i[1]))); g.DrawLines(&p, q.data(), (int)q.size()); };
    auto ring = [&](float cx, float cy, float r, float a = 0, float b = 360) { g.DrawArc(&p, S(x + cx - r), S(y + cy - r), S(2 * r), S(2 * r), a, b); };
    auto curve = [&](float a, float b, float d, float e, float f, float h, float i, float j) { g.DrawBezier(&p, S(x + a), S(y + b), S(x + d), S(y + e), S(x + f), S(y + h), S(x + i), S(y + j)); };
    switch (k) {
    case G_EYE: curve(2, 10, 6, 3.5f, 14, 3.5f, 18, 10); curve(18, 10, 14, 16.5f, 6, 16.5f, 2, 10); ring(10, 10, 2.4f); break;
    case G_DOWNLOAD: line({ 10, 3, 10, 12.5f }); line({ 6, 8.8f, 10, 12.8f, 14, 8.8f }); line({ 3.5f, 13.5f, 3.5f, 17, 16.5f, 17, 16.5f, 13.5f }); break;
    case G_AGENT: line({ 3.5f, 5.5f, 8, 10, 3.5f, 14.5f }); line({ 10.5f, 15, 16.5f, 15 }); break;
    case G_PULSE: line({ 2, 10, 6, 10, 8.3f, 4.5f, 12, 15.5f, 14, 10, 18, 10 }); break;
    case G_WINDOW: line({ 3, 4, 17, 4, 17, 16, 3, 16, 3, 4 }); line({ 7.7f, 7.7f, 12.3f, 12.3f }); line({ 12.3f, 7.7f, 7.7f, 12.3f }); break;
    case G_CLOCK: ring(10, 10, 7.2f); line({ 10, 5.8f, 10, 10, 13, 12 }); break;
    case G_LINK: line({ 10, 3.5f, 10, 16.5f }); line({ 3.5f, 10, 16.5f, 10 }); break;
    case G_MOON: { GraphicsPath m; m.AddArc(S(x + 2.5f), S(y + 2.5f), S(15), S(15), 5, 260); m.AddArc(S(x + 8.2f), S(y + .13f), S(11.67f), S(11.67f), 216, -163); m.CloseFigure(); g.DrawPath(&p, &m); break; }
    case G_SLEEP: curve(2.5f, 8, 6, 14.5f, 14, 14.5f, 17.5f, 8); line({ 10, 13, 10, 16 }); line({ 5.6f, 11.8f, 4.2f, 14.2f }); line({ 14.4f, 11.8f, 15.8f, 14.2f }); break;
    case G_POWER: ring(10, 10.8f, 6.6f, -55, 290); line({ 10, 3, 10, 9.5f }); break;
    case G_SCREEN: line({ 2.5f, 4, 17.5f, 4, 17.5f, 13.5f, 2.5f, 13.5f, 2.5f, 4 }); line({ 7, 17, 13, 17 }); break;
    case G_LANG: ring(10, 10, 7.2f); g.DrawEllipse(&p, S(x + 6.9f), S(y + 2.8f), S(6.2f), S(14.4f)); line({ 2.8f, 10, 17.2f, 10 }); break;
    case G_LIST: line({ 7, 5, 17, 5 }); line({ 7, 10, 17, 10 }); line({ 7, 15, 17, 15 }); for (float v : { 5.f, 10.f, 15.f }) line({ 3.2f, v, 3.4f, v }); break;
    case G_QUIT: line({ 5, 5, 15, 15 }); line({ 15, 5, 5, 15 }); break;
    default: break;
    }
}
static void menuDraw(DRAWITEMSTRUCT* d) {
    // In a right-to-left menu Windows hands over a mirrored surface. Switch that off and mirror the layout here, as in the window.
    auto* e = (Entry*)d->itemData; HDC dc = d->hDC; RECT rc = d->rcItem; DWORD layout = GetLayout(dc);
    POINT q[2] = { { rc.left, rc.top }, { rc.right, rc.bottom } }; LPtoDP(dc, q, 2);
    if (layout & LAYOUT_RTL) SetLayout(dc, 0);
    DPtoLP(dc, q, 2); int left = min(q[0].x, q[1].x) + (layout & LAYOUT_RTL ? 1 : 0), cw = abs(q[1].x - q[0].x), ch = q[1].y - q[0].y;
    HDC mem = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, cw, ch); HGDIOBJ old = SelectObject(mem, bm);
    {
        Graphics g(mem); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetPixelOffsetMode(PixelOffsetModeHalf); g.Clear(PANEL);
        float w = cw / g_scale, h = ch / g_scale; bool rtl = T().rtl; auto at = [&](float x, float n) { return rtl ? w - x - n : x; };
        if (e->line) { Pen p(HOT, S(1.2f)); g.DrawLine(&p, S(M_PADX), S(h / 2), S(w - M_PADX), S(h / 2)); }
        else {
            if ((d->itemState & ODS_SELECTED) && !e->dim) { GraphicsPath p; roundRect(p, 5, 1, w - 10, h - 2, 7); SolidBrush b(HOT); g.FillPath(&b, &p); }
            float ix = at(M_PADX, M_ICON), iy = (h - M_ICON) / 2;
            if (e->icon) { HDC t = g.GetHDC(); DrawIconEx(t, (int)S(ix), (int)S(iy), e->icon, (int)S(M_ICON), (int)S(M_ICON), 0, nullptr, DI_NORMAL); g.ReleaseHDC(t); }
            else glyph(g, e->glyph, ix, iy, e->checked ? AMBER : DIM);
            float tx = M_PADX + M_ICON + M_GAP, tw = w - tx - M_TAIL;
            Color ink = e->dim ? DIM : e->checked ? AMBER : INK;
            if (e->sub.empty()) text(g, e->title.c_str(), 14.5f, false, ink, at(tx, tw), 0, tw, h, START);
            else { text(g, e->title.c_str(), 14.5f, false, ink, at(tx, tw), 5, tw, 22, START); text(g, e->sub.c_str(), 12, false, DIM, at(tx, tw), 25, tw, 19, START); }
            float ax = at(w - M_TAIL + 6, 12) + 6, ay = h / 2; Pen p(e->checked ? AMBER : DIM, S(1.8f)); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); p.SetLineJoin(LineJoinRound);
            float s = rtl ? -1.f : 1.f;
            if (e->popup) { PointF v[3] = { { S(ax - 2 * s), S(ay - 4) }, { S(ax + 2 * s), S(ay) }, { S(ax - 2 * s), S(ay + 4) } }; g.DrawLines(&p, v, 3); }
            else if (e->checked) { PointF v[3] = { { S(ax - 5), S(ay) }, { S(ax - 1.5f), S(ay + 3.5f) }, { S(ax + 5), S(ay - 4) } }; g.DrawLines(&p, v, 3); }
        }
    }
    BitBlt(dc, left, q[0].y, cw, ch, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteObject(bm); DeleteDC(mem);
    if (layout & LAYOUT_RTL) SetLayout(dc, layout);
    ExcludeClipRect(dc, rc.left, rc.top, rc.right, rc.bottom);     // keeps Windows from drawing its own black submenu arrow on top
}
