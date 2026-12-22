#pragma once
#include "WuWaCameraExtensionHost.hpp"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace wuwa_gdi_ext {

inline std::wstring utf8_to_wide(const char* utf8) {
    if (!utf8 || !utf8[0]) return {};
    const int need = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (need <= 1) return {};
    std::wstring out(static_cast<size_t>(need - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out.data(), need);
    return out;
}

inline COLORREF role_rgb(int32_t role) {
    switch (role) {
    case WUWACAMERA_UI_COLOR_TITLE: return RGB(239, 245, 250);
    case WUWACAMERA_UI_COLOR_MUTED: return RGB(149, 169, 189);
    case WUWACAMERA_UI_COLOR_DISABLED: return RGB(117, 133, 150);
    case WUWACAMERA_UI_COLOR_ACCENT: return RGB(101, 205, 220);
    case WUWACAMERA_UI_COLOR_OK: return RGB(116, 216, 162);
    case WUWACAMERA_UI_COLOR_ERR: return RGB(243, 154, 124);
    default: return RGB(232, 239, 246);
    }
}

inline constexpr int nav_top = 58;
inline constexpr int content_bottom = 672;

inline bool contains(const RECT& r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

inline void fill(HDC dc, RECT rect, COLORREF color) {
    const auto brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

inline void draw_tab(HDC dc, RECT r, const wchar_t* label, bool selected) {
    if (selected) {
        fill(dc, {r.left, r.top, r.right, r.bottom - 2}, RGB(27, 37, 49));
        fill(dc, {r.left, r.bottom - 2, r.right, r.bottom}, RGB(101, 205, 220));
    }
    SetTextColor(dc, selected ? RGB(239, 245, 250) : RGB(149, 169, 189));
    r.left += 5; r.right -= 5;
    DrawTextW(dc, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

inline bool is_page_tab(const char* id) {
    return id && std::strncmp(id, "##wl_page_", 10) == 0;
}

struct DrawnButton {
    std::string id, label;
    RECT visible;
    bool enabled;
};

struct Context {
    HDC dc{}, measure_dc{};
    std::vector<DrawnButton>* drawn_buttons{};
    std::string* inspected_hit{};
    HFONT body_font{};
    HFONT title_font{};
    HFONT small_font{};
    bool measure_only{false};
    bool click_mode{false};
    bool clicked_any{false}, page_changed{false};
    int click_x{-1};
    int click_y{-1};

    int origin_x{20};
    int base_w{480};
    int cur_x{20};
    int cur_y{nav_top};
    int row_start_y{nav_top};
    int last_right{20};
    int last_bottom{nav_top};
    bool same_line_next{false};
    int same_line_gap{8};

    // 卡片两遍布局记录
    bool in_card{false};
    int card_idx{0};
    int card_left{20};
    int card_right{500};
    int card_top{0};
    std::vector<int> measured_card_heights;

    // 滚动区状态
    bool in_scroll{false};
    int scroll_saved_dc{0};
    int scroll_top{0};
    int scroll_bottom{0};
    int scroll_left{0};
    int scroll_right{0};
    int scroll_content_top{0};
    int scroll_offset{0};
    int scroll_max{0};
    RECT scroll_region{};

    int content_left() const {
        if (in_scroll) return scroll_left + 10;
        if (in_card) return card_left + 14;
        return origin_x;
    }

    int content_right() const {
        if (in_scroll) return scroll_right - 14; // 右侧留 4px 滚动条呼吸空间
        if (in_card) return card_right - 14;
        return origin_x + base_w;
    }

    void begin_item(int& out_x, int& out_y) {
        if (same_line_next) {
            out_x = last_right + same_line_gap;
            out_y = row_start_y;
            same_line_next = false;
        } else {
            out_x = content_left();
            out_y = cur_y;
            row_start_y = cur_y;
        }
    }

    void finish_item(int right, int bottom) {
        last_right = right;
        if (bottom > last_bottom) last_bottom = bottom;
        cur_y = (std::max)(cur_y, bottom);
    }

    RECT scroll_clip() const {
        return {scroll_left + 2, scroll_top + 2, scroll_right - 2, scroll_bottom - 2};
    }

    RECT visible_rect(const RECT& r) const {
        RECT visible{};
        const RECT panel_clip{origin_x, nav_top, origin_x + base_w, content_bottom};
        IntersectRect(&visible, &r, &panel_clip);
        if (in_scroll) {
            const RECT clip = scroll_clip();
            IntersectRect(&visible, &visible, &clip);
        }
        return visible;
    }

    bool visible_in_scroll(int top, int bottom) const {
        const RECT r{origin_x, top, origin_x + base_w, bottom};
        const RECT visible = visible_rect(r);
        return !IsRectEmpty(&visible);
    }

    bool hit_test(const RECT& r) const {
        return click_mode && !clicked_any && contains(visible_rect(r), click_x, click_y);
    }

    static int __cdecl api_begin_card(void* p, const char*) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        c->in_card = true;
        c->card_left = c->origin_x;
        c->card_right = c->origin_x + c->base_w;
        c->card_top = c->cur_y;
        if (!c->measure_only && !c->click_mode && c->dc &&
            c->card_idx < static_cast<int>(c->measured_card_heights.size())) {
            const int h = c->measured_card_heights[static_cast<size_t>(c->card_idx)];
            const auto br = CreateSolidBrush(RGB(27, 35, 47));
            const auto pen = CreatePen(PS_SOLID, 1, RGB(47, 59, 76));
            const auto ob = SelectObject(c->dc, br);
            const auto op = SelectObject(c->dc, pen);
            RoundRect(c->dc, c->card_left, c->card_top, c->card_right, c->card_top + h, 10, 10);
            SelectObject(c->dc, ob);
            SelectObject(c->dc, op);
            DeleteObject(br);
            DeleteObject(pen);
        }
        c->cur_y += 12;
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
        return 1;
    }

    static void __cdecl api_end_card(void* p) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        c->cur_y += 12;
        const int h = c->cur_y - c->card_top;
        if (c->measure_only) {
            c->measured_card_heights.push_back(h);
        }
        ++c->card_idx;
        c->in_card = false;
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
    }

    static void __cdecl api_vspace(void* p, float px) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        c->cur_y += static_cast<int>(std::lround(px));
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
    }

    static void __cdecl api_same_line(void* p, float spacing) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = true;
        c->same_line_gap = static_cast<int>(std::lround(spacing));
    }

    static void __cdecl api_text(void* p, const char* utf8, int32_t role) {
        auto* c = static_cast<Context*>(p);
        if (!utf8) return;
        int x{}, y{};
        c->begin_item(x, y);
        const int right = c->content_right();
        const int h = 20;
        if (!c->measure_only && !c->click_mode && c->dc && c->visible_in_scroll(y, y + h)) {
            const auto ws = utf8_to_wide(utf8);
            const auto old_f = SelectObject(c->dc, c->body_font);
            SetTextColor(c->dc, role_rgb(role));
            RECT r{x, y, right, y + h};
            DrawTextW(c->dc, ws.c_str(), -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(c->dc, old_f);
        }
        c->finish_item(right, y + h);
    }

    static void __cdecl api_text_wrapped(void* p, const char* utf8, int32_t role) {
        auto* c = static_cast<Context*>(p);
        if (!utf8 || !utf8[0]) return;
        int x{}, y{};
        c->begin_item(x, y);
        const int right = c->content_right();
        const auto ws = utf8_to_wide(utf8);
        int h = 18;
        if (c->measure_dc) {
            const auto old_f = SelectObject(c->measure_dc, c->small_font);
            RECT calc{x, y, right, y + 120};
            h = (std::max)(18, static_cast<int>(DrawTextW(c->measure_dc, ws.c_str(), -1, &calc,
                DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX)));
            SelectObject(c->measure_dc, old_f);
        }
        if (!c->measure_only && !c->click_mode && c->dc && c->visible_in_scroll(y, y + h)) {
            const auto old_f = SelectObject(c->dc, c->small_font);
            SetTextColor(c->dc, role_rgb(role));
            RECT r{x, y, right, y + h};
            DrawTextW(c->dc, ws.c_str(), -1, &r, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
            SelectObject(c->dc, old_f);
        }
        c->finish_item(right, y + h);
    }

    static void __cdecl api_card_header(void* p, const char* title, const char* badge, int32_t badge_role) {
        auto* c = static_cast<Context*>(p);
        int x{}, y{};
        c->begin_item(x, y);
        const int right = c->content_right();
        const int row_h = 26;
        if (!c->measure_only && !c->click_mode && c->dc && c->visible_in_scroll(y, y + row_h)) {
            const auto wt = utf8_to_wide(title ? title : "");
            const auto old_f = SelectObject(c->dc, c->title_font ? c->title_font : c->body_font);
            SetTextColor(c->dc, RGB(239, 245, 250));
            RECT tr{x, y, right, y + row_h};
            DrawTextW(c->dc, wt.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (badge && badge[0]) {
                const auto wb = utf8_to_wide(badge);
                SelectObject(c->dc, c->small_font ? c->small_font : c->body_font);
                SIZE bsz{};
                GetTextExtentPoint32W(c->dc, wb.c_str(), static_cast<int>(wb.size()), &bsz);
                const int bw = (std::min)((right - x) * 58 / 100, static_cast<int>(bsz.cx) + 18);
                const int bh = 22;
                RECT br_rect{right - bw, y + (row_h - bh) / 2, right, y + (row_h - bh) / 2 + bh};
                const COLORREF bc = role_rgb(badge_role);
                const auto br = CreateSolidBrush(RGB(23, 36, 49));
                const auto pen = CreatePen(PS_SOLID, 1, bc);
                const auto ob = SelectObject(c->dc, br);
                const auto op = SelectObject(c->dc, pen);
                RoundRect(c->dc, br_rect.left, br_rect.top, br_rect.right, br_rect.bottom, 20, 20);
                SelectObject(c->dc, ob);
                SelectObject(c->dc, op);
                DeleteObject(br);
                DeleteObject(pen);
                SetTextColor(c->dc, bc);
                RECT text_r{br_rect.left + 6, br_rect.top, br_rect.right - 6, br_rect.bottom};
                DrawTextW(c->dc, wb.c_str(), -1, &text_r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            SelectObject(c->dc, old_f);
        }
        c->finish_item(right, y + row_h);
    }

    static void __cdecl api_divider(void* p) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        const int y = c->cur_y + 5;
        if (!c->measure_only && !c->click_mode && c->dc && c->visible_in_scroll(y - 1, y + 1)) {
            const auto pen = CreatePen(PS_SOLID, 1, RGB(47, 59, 76));
            const auto op = SelectObject(c->dc, pen);
            MoveToEx(c->dc, c->content_left(), y, nullptr);
            LineTo(c->dc, c->content_right(), y);
            SelectObject(c->dc, op);
            DeleteObject(pen);
        }
        c->cur_y += 11;
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
    }

    static int __cdecl api_check_box(void* p, const char*, const char* label, int32_t* value_inout, int32_t enabled) {
        auto* c = static_cast<Context*>(p);
        if (!label || !value_inout) return 0;
        int x{}, y{};
        c->begin_item(x, y);
        const int right = c->content_right();
        const int h = 24;
        const RECT hit{x, y, right, y + h};
        const bool val = (*value_inout != 0);
        if (!c->measure_only && !c->click_mode && c->dc && c->visible_in_scroll(y, y + h)) {
            const int box = 16;
            const int cy = y + h / 2;
            const RECT b{x, cy - box / 2, x + box, cy + box / 2};
            const COLORREF fill = (enabled && val) ? RGB(34, 65, 83) : RGB(35, 43, 55);
            const COLORREF border = (enabled && val) ? RGB(101, 205, 220) : RGB(65, 78, 96);
            const auto br = CreateSolidBrush(fill);
            const auto pen = CreatePen(PS_SOLID, 1, border);
            const auto ob = SelectObject(c->dc, br);
            const auto op = SelectObject(c->dc, pen);
            RoundRect(c->dc, b.left, b.top, b.right, b.bottom, 4, 4);
            SelectObject(c->dc, ob);
            SelectObject(c->dc, op);
            DeleteObject(br);
            DeleteObject(pen);
            if (val) {
                const auto ck = CreatePen(PS_SOLID, 2, enabled ? RGB(101, 205, 220) : RGB(117, 133, 150));
                const auto ock = SelectObject(c->dc, ck);
                MoveToEx(c->dc, b.left + 3, cy, nullptr);
                LineTo(c->dc, b.left + 7, b.bottom - 4);
                LineTo(c->dc, b.right - 3, b.top + 4);
                SelectObject(c->dc, ock);
                DeleteObject(ck);
            }
            const auto ws = utf8_to_wide(label);
            const auto old_f = SelectObject(c->dc, c->body_font);
            SetTextColor(c->dc, enabled ? RGB(232, 239, 246) : RGB(117, 133, 150));
            RECT tr{b.right + 9, y, right, y + h};
            DrawTextW(c->dc, ws.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(c->dc, old_f);
        }
        c->finish_item(right, y + h);
        if (enabled && c->hit_test(hit)) {
            c->clicked_any = true;
            *value_inout = val ? 0 : 1;
            return 1;
        }
        return 0;
    }

    static int __cdecl api_pill_button(void* p, const char* id, const char* label, float w, float h, int32_t selected, int32_t enabled) {
        auto* c = static_cast<Context*>(p);
        if (!label) return 0;
        int x{}, y{};
        c->begin_item(x, y);
        const int iw = (std::min)((std::max)(0, c->content_right() - x),
            (std::max)(0, static_cast<int>(std::lround(w))));
        const int ih = (std::max)(22, static_cast<int>(std::lround(h)));
        const RECT r{x, y, x + iw, y + ih};
        const bool page_tab = is_page_tab(id);
        const RECT visible = c->visible_rect(r);
        if (!c->measure_only && c->drawn_buttons && id && !IsRectEmpty(&visible))
            c->drawn_buttons->push_back({id, label, visible, enabled != 0});
        if (!c->measure_only && !c->click_mode && c->dc && !IsRectEmpty(&visible)) {
            if (page_tab) {
                const auto old_f = SelectObject(c->dc, c->body_font);
                draw_tab(c->dc, r, utf8_to_wide(label).c_str(), selected != 0);
                SelectObject(c->dc, old_f);
            } else {
            const COLORREF fill = (enabled && selected) ? RGB(34, 65, 83) : RGB(35, 43, 55);
            const COLORREF border = (enabled && selected) ? RGB(101, 205, 220) : RGB(65, 78, 96);
            const auto br = CreateSolidBrush(fill);
            const auto pen = CreatePen(PS_SOLID, (enabled && selected) ? 1 : 1, border);
            const auto ob = SelectObject(c->dc, br);
            const auto op = SelectObject(c->dc, pen);
            RoundRect(c->dc, r.left, r.top, r.right, r.bottom, 8, 8);
            SelectObject(c->dc, ob);
            SelectObject(c->dc, op);
            DeleteObject(br);
            DeleteObject(pen);
            const auto ws = utf8_to_wide(label);
            const auto old_f = SelectObject(c->dc, c->body_font);
            SetTextColor(c->dc, enabled ? RGB(232, 239, 246) : RGB(117, 133, 150));
            RECT tr{r.left + 6, r.top, r.right - 6, r.bottom};
            DrawTextW(c->dc, ws.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(c->dc, old_f);
            }
        }
        c->finish_item(r.right, r.bottom);
        if (enabled && c->hit_test(r)) {
            c->clicked_any = true;
            if (c->inspected_hit) {
                *c->inspected_hit = id ? id : "";
                return 0;
            }
            c->page_changed = page_tab && !selected;
            return 1;
        }
        return 0;
    }

    static int __cdecl api_begin_scroll(void* p, const char*, float width, float height) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        const int left = c->content_left();
        const int right = width > 0.0f
            ? (std::min)(left + static_cast<int>(std::lround(width)), c->content_right()) : c->content_right();
        const int top = c->cur_y;
        const int h = std::clamp(static_cast<int>(std::lround(height)), 0,
            (std::max)(0, content_bottom - 16 - top));
        const int bottom = top + h;
        c->in_scroll = true;
        c->scroll_left = left;
        c->scroll_right = right;
        c->scroll_top = top;
        c->scroll_bottom = bottom;
        c->scroll_region = c->scroll_clip();
        if (!c->measure_only && !c->click_mode && c->dc) {
            const auto br = CreateSolidBrush(RGB(20, 26, 36));
            const auto pen = CreatePen(PS_SOLID, 1, RGB(47, 59, 76));
            const auto ob = SelectObject(c->dc, br);
            const auto op = SelectObject(c->dc, pen);
            RoundRect(c->dc, left, top, right, bottom, 8, 8);
            SelectObject(c->dc, ob);
            SelectObject(c->dc, op);
            DeleteObject(br);
            DeleteObject(pen);
            c->scroll_saved_dc = SaveDC(c->dc);
            const auto clip = c->scroll_region;
            IntersectClipRect(c->dc, clip.left, clip.top, clip.right, clip.bottom);
        }
        c->scroll_content_top = top + 8 - c->scroll_offset;
        c->cur_y = c->scroll_content_top;
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
        return 1;
    }

    static void __cdecl api_end_scroll(void* p) {
        auto* c = static_cast<Context*>(p);
        c->same_line_next = false;
        const int content_h = (c->cur_y - c->scroll_content_top) + 12;
        const int view_h = c->scroll_bottom - c->scroll_top;
        c->scroll_max = (std::max)(0, content_h - view_h);
        if (!c->measure_only && !c->click_mode && c->dc) {
            if (c->scroll_saved_dc) {
                RestoreDC(c->dc, c->scroll_saved_dc);
                c->scroll_saved_dc = 0;
            }
            if (c->scroll_max > 0 && view_h >= 32) {
                const int track_top = c->scroll_top + 6;
                const int track_h = view_h - 12;
                const int thumb_h = std::clamp(track_h * view_h / (std::max)(view_h, content_h), 12, track_h);
                const int clamped = std::clamp(c->scroll_offset, 0, c->scroll_max);
                const int thumb_y = track_top + (track_h - thumb_h) * clamped / c->scroll_max;
                const auto br = CreateSolidBrush(RGB(76, 118, 138));
                const auto pen = CreatePen(PS_SOLID, 1, RGB(76, 118, 138));
                const auto ob = SelectObject(c->dc, br);
                const auto op = SelectObject(c->dc, pen);
                RoundRect(c->dc, c->scroll_right - 8, thumb_y, c->scroll_right - 3, thumb_y + thumb_h, 4, 4);
                SelectObject(c->dc, ob);
                SelectObject(c->dc, op);
                DeleteObject(br);
                DeleteObject(pen);
            }
        }
        c->in_scroll = false;
        c->cur_y = c->scroll_bottom;
        c->row_start_y = c->cur_y;
        c->last_bottom = c->cur_y;
    }

    static float __cdecl api_get_avail_width(void* p) {
        const auto* c = static_cast<const Context*>(p);
        return static_cast<float>((std::max)(0, c->content_right() - c->content_left()));
    }

    WuWaCameraUiApiV1 make_api(uint32_t language) const {
        return WuWaCameraUiApiV1{
            sizeof(WuWaCameraUiApiV1),
            static_cast<float>(base_w),
            language,
            1u,
            &api_begin_card,
            &api_end_card,
            &api_vspace,
            &api_same_line,
            &api_text,
            &api_text_wrapped,
            &api_card_header,
            &api_divider,
            &api_check_box,
            &api_pill_button,
            &api_begin_scroll,
            &api_end_scroll,
            &api_get_avail_width
        };
    }
};

class PanelFonts {
    static HFONT make(const wchar_t* face, int height, int weight) {
        return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
    }

public:
    HFONT body{}, title{}, small{}, module{};
    explicit PanelFonts(int language) {
        constexpr const wchar_t* faces[]{L"Microsoft YaHei UI", L"Segoe UI", L"Yu Gothic UI",
            L"Malgun Gothic", L"Segoe UI", L"Microsoft JhengHei UI"};
        const auto* face = faces[std::clamp(language, 0, 5)];
        body = make(face, 16, FW_NORMAL);
        title = make(face, 17, FW_SEMIBOLD);
        small = make(face, 13, FW_NORMAL);
        module = make(face, 18, FW_BOLD);
    }
    PanelFonts(const PanelFonts&) = delete;
    PanelFonts& operator=(const PanelFonts&) = delete;
    ~PanelFonts() {
        for (const auto font : {body, title, small, module})
            if (font) DeleteObject(font);
    }
    static HFONT usable(HFONT font) {
        return font ? font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
};

struct RenderResult {
    int scroll_max{0};
    int scroll_offset{0};
    RECT scroll_region{};
    bool clicked{false};
};

inline RenderResult render_extension_tab(
    const wuwa_ext_host::RegisteredTab& tab, HDC dc, const PanelFonts& fonts,
    uint32_t language, int scroll_offset, bool click_mode, int click_x, int click_y,
    std::vector<DrawnButton>* drawn_buttons = nullptr, int width = 480, std::string* inspected_hit = nullptr) {
    if (!tab.desc.render_tab) return {};
    HDC measure_dc = CreateCompatibleDC(dc);
    const auto run = [&](bool measure, bool click, int offset, const std::vector<int>& card_heights) {
        Context ctx;
        ctx.dc = dc;
        ctx.measure_dc = measure_dc;
        ctx.body_font = PanelFonts::usable(fonts.body);
        ctx.title_font = PanelFonts::usable(fonts.title);
        ctx.small_font = PanelFonts::usable(fonts.small);
        ctx.base_w = width;
        ctx.measured_card_heights = card_heights;
        ctx.measure_only = measure;
        ctx.click_mode = click;
        ctx.click_x = click_x;
        ctx.click_y = click_y;
        ctx.scroll_offset = offset;
        ctx.drawn_buttons = drawn_buttons;
        ctx.inspected_hit = inspected_hit;
        const auto api = ctx.make_api(language);
        tab.desc.render_tab(tab.desc.user_data, &api, &ctx);
        return ctx;
    };

    auto measured = run(true, false, 0, {});
    int clamped = std::clamp(scroll_offset, 0, measured.scroll_max);
    int saved = 0;
    if (dc && !click_mode) {
        saved = SaveDC(dc);
        IntersectClipRect(dc, 20, nav_top, 20 + width, content_bottom);
    }
    const auto pass = run(false, click_mode, clamped, measured.measured_card_heights);
    if (saved) RestoreDC(dc, saved);
    if (pass.clicked_any) {
        measured = run(true, false, 0, {});
        clamped = pass.page_changed ? 0 : std::clamp(clamped, 0, measured.scroll_max);
    }
    if (measure_dc) DeleteDC(measure_dc);
    return {measured.scroll_max, clamped, measured.scroll_region, pass.clicked_any};
}

} // namespace wuwa_gdi_ext
