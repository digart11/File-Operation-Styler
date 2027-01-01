// Standalone Win32 checks. WH_EDITING supplies inert Windhawk APIs; no hooks
// are installed and no Explorer process or file operation is touched.
#include <windows.h>

// Only the animation fixture injects DPI. The original pass still uses the
// actual window DPI. USER32 continues to supply real non-client dimensions.
static UINT animationTestDpi;
static UINT AnimationWindowDpi(HWND window)
{
    return animationTestDpi ? animationTestDpi : GetDpiForWindow(window);
}
#define GetDpiForWindow AnimationWindowDpi
#include "../file-operation-styler.wh.cpp"
#undef GetDpiForWindow
#include <cstdio>
#include <cstdlib>

namespace
{
    int checks = 0;
    void Check(bool value, const char *message)
    {
        ++checks;
        if (!value)
        {
            std::fprintf(stderr, "FAIL: %s\n", message);
            std::exit(1);
        }
    }

    void CheckAdaptiveMicaPalette()
    {
        auto saved = g_settings;
        g_settings = ModSettings{};
        g_settings.customizationEnabled = true;
        g_settings.applyNativeColors = true;
        g_settings.preset = L"glass";
        g_settings.glassEffect = L"mica";
        g_settings.theme = MakePresetTheme(L"glass");
        const auto classic = g_settings.theme;
        Check(!UsesAdaptiveMicaPalette() && !NeedsPaletteRefresh(),
              "classic Mica remains the default");
        Check(BuildDrawingTheme().background == classic.background &&
              HeaderAndFooterSecondaryText(classic) == RGB(184, 202, 218),
              "classic Glass preserves prior rendering colors");

        g_settings.adaptiveMicaPalette = true;
        Check(UsesAdaptiveMicaPalette() && NeedsPaletteRefresh(),
              "adaptive Mica queues palette refresh without accent tracking");
        for (auto effect : {L"mica", L"micaAlt"})
        {
            g_settings.glassEffect = effect;
            Check(UsesAdaptiveMicaPalette(), "Mica and Mica Alt use adaptive colors");
            for (auto preset : {L"light", L"graphite"})
            {
                const auto system = MakePresetTheme(preset);
                auto result = ApplyAdaptiveMicaPalette(classic, system);
                Check(result.background == system.background &&
                      result.graphSurface == system.graphSurface &&
                      result.primaryText == system.primaryText &&
                      result.secondaryText == system.secondaryText &&
                      result.actionText == system.primaryText &&
                      result.actionSurface == system.actionSurface &&
                      result.inactive == system.inactive &&
                      result.graphGrid == system.graphGrid &&
                      result.actionBorder == system.actionBorder,
                      "adaptive Mica maps system surface, text and track colors");
                Check(result.accent == classic.accent && result.graphLine == classic.graphLine &&
                      result.graphFill == classic.graphFill &&
                      HeaderAndFooterSecondaryText(result) == system.secondaryText,
                      "adaptive text is not forced blue and accent stays independent");
                g_settings.overrideBackground = g_settings.overridePrimary =
                    g_settings.overrideSecondary = g_settings.overrideInactive = true;
                result = ApplyAdaptiveMicaPalette(classic, system);
                Check(result.background == classic.background &&
                      result.graphSurface == classic.graphSurface &&
                      result.primaryText == classic.primaryText &&
                      result.actionText == classic.actionText &&
                      result.secondaryText == classic.secondaryText &&
                      result.inactive == classic.inactive &&
                      result.graphGrid == classic.graphGrid &&
                      result.actionBorder == classic.actionBorder,
                      "manual color overrides remain authoritative");
                g_settings.overrideBackground = g_settings.overridePrimary =
                    g_settings.overrideSecondary = g_settings.overrideInactive = false;
            }
        }
        for (auto effect : {L"acrylic", L"blur"})
        {
            g_settings.glassEffect = effect;
            Check(!UsesAdaptiveMicaPalette() && BuildDrawingTheme().background == classic.background,
                  "adaptive Mica does not change Acrylic or Custom Blur");
        }
        g_settings.glassEffect = L"mica";
        g_settings.customizationEnabled = false;
        Check(!UsesAdaptiveMicaPalette(), "customization off does not enable adaptive Mica");
        g_settings = saved;
    }

    HWND __cdecl NoProgressWindow(OperationTileElement *) { return nullptr; }
    ATOM WINAPI NoElement(PCWSTR) { return 0; }
    bool exerciseResizeReentry = false;
    int nestedResizeCalls = 0;
    LRESULT CALLBACK TestHostSubclass(HWND window, UINT message, WPARAM wParam,
                                      LPARAM lParam, UINT_PTR id, DWORD_PTR)
    {
        if (RouteTransferScrollMessage(window, message, wParam, lParam))
            return 0;
        if (exerciseResizeReentry && message == WM_SIZE &&
            GetRegisteredTileCountForHost(window))
        {
            // Simulate Explorer requesting layout synchronously during the
            // SetWindowPos issued by our outer resize.
            ++nestedResizeCalls;
            Check(!ResizeOperationStatusWindowForMode(window, false, 0),
                  "own resize cannot recursively enter custom host sizing");
        }
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, TestHostSubclass, id);
        return DefSubclassProc(window, message, wParam, lParam);
    }

    bool failDuringScrollUpdate = false;
    bool retireDuringScrollUpdate = false;
    LRESULT CALLBACK TestScrollBarSubclass(HWND window, UINT message, WPARAM wParam,
                                           LPARAM lParam, UINT_PTR id, DWORD_PTR)
    {
        if (failDuringScrollUpdate && message == WM_WINDOWPOSCHANGING)
        {
            failDuringScrollUpdate = false;
            FailHostTransferViewport(GetParent(window), L"test-reentrant-failure");
        }
        if (retireDuringScrollUpdate && message == WM_WINDOWPOSCHANGING)
        {
            retireDuringScrollUpdate = false;
            ForgetHostTransferViewport(GetParent(window));
        }
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, TestScrollBarSubclass, id);
        return DefSubclassProc(window, message, wParam, lParam);
    }

    void CheckGeometry()
    {
        for (UINT dpi : {96U, 120U, 144U, 192U})
        {
            int barWidth = GetSystemMetricsForDpi(SM_CXVSCROLL, dpi);
            Check(barWidth > 0, "DPI-specific scrollbar width");
            std::printf("DPI %u: scrollbar width %d px\n", dpi, barWidth);
            for (int logicalRow : {148, 226})
            {
                int row = MulDiv(logicalRow, dpi, 96);
                int footer = MulDiv(52, dpi, 96);
                int nonClient = MulDiv(31, dpi, 96);
                for (int count : {1, 2, 3, 4, 6, 10})
                {
                    int desired = count * row + footer;
                    int height = std::min(desired, 1040 - 20 - nonClient);
                    TransferViewport viewport{};
                    Check(CalculateTransferViewport(count, row, MulDiv(570, dpi, 96),
                        height, footer, barWidth, INT_MAX, &viewport), "valid geometry");
                    Check(viewport.rowHeight == row, "row heights never compress");
                    Check(viewport.scrollBarWidth == (height < desired ? barWidth : 0),
                          "scrollbar exists exactly when content overflows");
                    Check(viewport.offset == std::max(count * row + footer - height, 0),
                          "bottom offset reaches final row");
                    Check(viewport.bounds.bottom == height - footer - 1,
                          "footer seam remains outside viewport");
                    Check(count * row - viewport.offset == viewport.bounds.bottom + 1,
                          "last row reaches the existing footer seam");
                    Check(CalculateTransferViewport(count, row, 570, height, footer,
                        barWidth, -10, &viewport) && viewport.offset == 0,
                        "negative offsets clamp to top");
                }
            }
        }
        TransferViewport viewport{};
        Check(!CalculateTransferViewport(0, 148, 570, 400, 52, 17, 0, &viewport),
              "empty hosts have no custom viewport");
        Check(!CalculateTransferViewport(10, 226, 570, 53, 52, 17, 0, &viewport),
              "unusable viewport rejected");
        Check(!CalculateTransferViewport(10, 226, 570, 900, 52, 0, 0, &viewport),
              "missing scrollbar metrics rejected");
        Check(!CalculateTransferViewport(INT_MAX, 226, 570, 900, 52, 17, 0, &viewport),
              "content extent overflow rejected");
    }

    void AddRow(HWND host, unsigned identity)
    {
        auto *tile = reinterpret_cast<OperationTileElement *>(
            static_cast<ULONG_PTR>(identity));
        CircleState circle{};
        circle.tile = tile;
        circle.hostWindow = host;
        circle.circleWindow = CreateWindowExW(0, kCircleWindowClass, nullptr,
            WS_CHILD, 0, 0, 1, 1, host, nullptr, g_circleClassInstance, nullptr);
        circle.infoWindow = CreateWindowExW(0, kInfoPanelWindowClass, nullptr,
            WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 1, 1, host, nullptr,
            g_circleClassInstance, nullptr);
        Check(circle.circleWindow && circle.infoWindow, "create mod-owned row windows");
        g_circles.push_back(circle);
        TransferSummaryState summary{};
        summary.tile = tile;
        summary.displayModeKnown = true;
        summary.expanded = true;
        g_transferSummaries.push_back(summary);
    }

    void CheckRows(HWND host, bool glass)
    {
        TransferViewport viewport{};
        Check(GetTransferViewport(host, &viewport), "host viewport available");
        for (size_t index = 0; index < viewport.tiles.size(); ++index)
        {
            int top = 0, bottom = 0;
            Check(GetMultiTileSlotBounds(viewport.tiles[index], host, &top, &bottom),
                  "every transfer has a mapping");
            Check(top == static_cast<int>(index) * viewport.rowHeight - viewport.offset &&
                  bottom - top == viewport.rowHeight, "shared row mapping");
            auto it = std::find_if(g_circles.begin(), g_circles.end(),
                [&](CircleState const &row) { return row.tile == viewport.tiles[index]; });
            Check(it != g_circles.end() && it->positionY == top +
                  ScaleForDpi(kCircleHostY, viewport.dpi), "circle uses shared row mapping");
            if (glass)
            {
                Check(!(GetWindowLongPtrW(it->infoWindow, GWL_STYLE) & WS_VISIBLE),
                      "Glass keeps information child windows hidden");
            }
            else if (bottom <= 0 || top >= viewport.bounds.bottom)
            {
                Check(!(GetWindowLongPtrW(it->infoWindow, GWL_STYLE) & WS_VISIBLE),
                      "non-Glass offscreen rows hidden");
            }
            else
            {
                RECT screen{}, clip{};
                Check(GetWindowRect(it->infoWindow, &screen), "panel rectangle");
                POINT origin{screen.left, screen.top};
                ScreenToClient(host, &origin);
                Check(origin.y == top, "non-Glass panel uses shared row mapping");
                HRGN region = CreateRectRgn(0, 0, 0, 0);
                Check(GetWindowRgn(it->infoWindow, region) != ERROR, "panel clipping region");
                GetRgnBox(region, &clip);
                DeleteObject(region);
                Check(origin.y + clip.top >= 0 &&
                      origin.y + clip.bottom <= viewport.bounds.bottom,
                      "panel cannot cover footer or escape viewport");
            }
        }
        for (int y = 0; y < viewport.bounds.bottom; ++y)
        {
            int expected = (y + viewport.offset) / viewport.rowHeight;
            int top = 0, bottom = 0;
            Check(expected < static_cast<int>(viewport.tiles.size()) &&
                GetMultiTileSlotBounds(viewport.tiles[expected], host, &top, &bottom) &&
                y >= top && y < bottom, "pointer inverse mapping matches presentation");
        }
    }

    void CheckPaintClipping(HWND host)
    {
        TransferViewport viewport{};
        Check(GetTransferViewport(host, &viewport), "paint viewport");
        RECT client{};
        GetClientRect(host, &client);
        HDC dc = CreateCompatibleDC(nullptr);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = client.right;
        info.bmiHeader.biHeight = -client.bottom;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void *pixels = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        Check(dc && bitmap && pixels, "paint clipping test bitmap");
        HGDIOBJ previous = SelectObject(dc, bitmap);
        auto *bits = static_cast<DWORD *>(pixels);
        constexpr DWORD untouched = 0xFF113355;
        for (int top : {-viewport.rowHeight / 2,
                        static_cast<int>(viewport.bounds.bottom) - viewport.rowHeight / 2})
        {
            std::fill_n(bits, client.right * client.bottom, untouched);
            RECT row{0, top, viewport.bounds.right, top + viewport.rowHeight};
            g_glassTransparentInfoPanelPaint = true;
            DrawInfoPanelFrame(g_circles.front().infoWindow, dc, row, &viewport.bounds);
            g_glassTransparentInfoPanelPaint = false;
            GdiFlush();
            int ink = 0, escaped = 0;
            for (int y = 0; y < client.bottom; ++y)
                for (int x = 0; x < client.right; ++x)
                    if (bits[y * client.right + x] != untouched)
                    {
                        ++ink;
                        if (x >= viewport.bounds.right || y >= viewport.bounds.bottom)
                            ++escaped;
                    }
            Check(ink > 0 && escaped == 0,
                  "Glass row rasterization cannot escape viewport or cover footer/scrollbar");
        }
        // A partially visible Glass header must not replace the host's clip.
        // Supply a structured DirectUI fragment so the accent run is drawn.
        StrToID_Original = [](PCWSTR name) -> ATOM { return !lstrcmpW(name, L"eltFirstLocation"); };
        Element_FindDescendent_Original = [](DirectUI::Element *, unsigned short)
        { return reinterpret_cast<DirectUI::Element *>(&g_circles); };
        Element_GetContentString_Optional = [](DirectUI::Element *, DirectUI::Value **) -> PCWSTR
        { return L"Visible structured location"; };
        Value_Release_Original = [](DirectUI::Value *) {};
        int headerEnd = ScaleForDpi(190, viewport.dpi);
        RECT headerClip{ScaleForDpi(156, viewport.dpi), 0, headerEnd, ScaleForDpi(26, viewport.dpi)};
        std::fill_n(bits, client.right * client.bottom, untouched);
        g_glassTransparentInfoPanelPaint = true;
        DrawInfoPanelFrame(g_circles.front().infoWindow, dc, {0, 0, viewport.bounds.right, viewport.rowHeight},
                           &headerClip);
        g_glassTransparentInfoPanelPaint = false;
        StrToID_Original = NoElement;
        Element_FindDescendent_Original = nullptr;
        Element_GetContentString_Optional = nullptr;
        Value_Release_Original = nullptr;
        GdiFlush();
        int headerInk = 0, outsideClip = 0;
        for (int y = 0; y < client.bottom; ++y)
            for (int x = 0; x < client.right; ++x)
                if (bits[y * client.right + x] != untouched)
                {
                    ++headerInk;
                    if (!PtInRect(&headerClip, {x, y}))
                        ++outsideClip;
                }
        Check(headerInk && !outsideClip, "structured header preserves the Glass viewport clip");
        SelectObject(dc, previous);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }

    void CheckHeaderFitting()
    {
        auto units = [](std::wstring const &text, bool)
        {
            return static_cast<float>(text.size());
        };
        auto fit = [&](std::wstring name, int limit)
        {
            HeaderFragment part{name, true, 0, units(name, true)};
            if (!FitLocation(part, static_cast<float>(limit), units))
                return std::wstring{};
            Check(units(name, true) == part.width && part.width <= limit,
                  "measured link matches the text to be drawn");
            return name;
        };
        // Retain steveji2021's PR #10 cases and exercise adjacent clusters.
        Check(fit(L"home", 4) == L"home", "short location unchanged");
        Check(fit(L"abcdef", 3) == L"a\u2026f", "middle ellipsis preserves both ends");
        Check(fit(L"abcdef", 0).empty(), "no link fits a zero budget");
        Check(fit(L"\\\\NAS\\folder\\home", 9) == L"\\\\NA\u2026home", "UNC endpoints");
        Check(fit(L"\U0001F600abc\U0001F600", 2) == L"\u2026", "whole surrogates only");
        Check(fit(L"\U0001F600abc\U0001F600", 5) == L"\U0001F600\u2026\U0001F600",
              "supplementary characters at both ends");
        Check(fit(L"e\u0301abcA\u030A", 5) == L"e\u0301\u2026A\u030A",
              "accent marks stay with their base characters");
        Check(fit(L"\U0001F469\u200D\U0001F4BBabc\u2708\uFE0F", 8) ==
              L"\U0001F469\u200D\U0001F4BB\u2026\u2708\uFE0F",
              "joined emoji and variation selectors stay intact");
        Check(fit(L"\U0001F44D\U0001F3FDabc", 4) == L"\u2026",
              "skin tone modifier stays with emoji");
        Check(fit(L"\U0001F1EB\U0001F1F7abc", 4) == L"\u2026",
              "a regional indicator flag pair stays intact");

        for (UINT dpi : {96U, 120U, 144U, 192U})
        {
            int left = ScaleForDpi(156, dpi), right = ScaleForDpi(546, dpi);
            RECT pause{ScaleForDpi(478, dpi), 0, ScaleForDpi(510, dpi), 32};
            Check(HeaderTextWidth(left, right, pause, dpi) ==
                      pause.left - ScaleForDpi(4, dpi) - left,
                  "header stops before the visible pause control");
            g_settings.hideSmallControlButtons = true;
            Check(HeaderTextWidth(left, right, {}, dpi) == right - left,
                  "hidden controls return the full header width");
            g_settings.hideSmallControlButtons = false;
        }

        std::wstring start = L"  De ", first = L"Maison", middle = L" vers ",
                     second = L"Destination", end = L".";
        HeaderFragment parts[] = {{start, false}, {first, true}, {middle, false},
                                  {second, true}, {end, false}};
        Check(FitHeaderFragments(parts, 20, units) &&
              start == L"De" && middle == L"vers" && end == L"." && parts[4].gap == 0 &&
              first == L"Ma\u2026on" && second == L"De\u2026on",
              "budget includes localized words, spaces and punctuation");
        first = L"AA";
        second = L"Destination";
        Check(FitHeaderFragments(parts, 20, units) && first == L"AA" &&
              second == L"Dest\u2026ion", "short source yields space to destination");
        second.clear();
        first = L"Destination";
        Check(FitHeaderFragments(parts, 20, units) && first == L"Destination",
              "single location uses all available room");
        Check(!FitHeaderFragments(parts, 9, units), "no room for a link uses sentence fallback");
    }

    void CheckHost(bool glass, unsigned identityBase)
    {
        // A tool window beyond the virtual desktop exercises real USER32
        // controls without displaying a window or taking user focus.
        HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"",
            WS_OVERLAPPEDWINDOW, GetSystemMetrics(SM_XVIRTUALSCREEN) +
                GetSystemMetrics(SM_CXVIRTUALSCREEN) + 2000, 20, 570, 700,
            nullptr, nullptr, g_circleClassInstance, nullptr);
        Check(host != nullptr, "create isolated test host");
        Check(SetWindowSubclass(host, TestHostSubclass, 1, 0), "test-only scroll routing");
        ShowWindow(host, SW_SHOWNOACTIVATE);
        g_settings.customizationEnabled = true;
        g_settings.preset = glass ? L"glass" : L"blueDark";
        for (unsigned i = 0; i < 10; ++i)
            AddRow(host, identityBase + i);
        RECT current{}, client{};
        GetWindowRect(host, &current);
        GetClientRect(host, &client);
        WINDOWPOS nativeSize{};
        nativeSize.cx = current.right - current.left;
        nativeSize.cy = current.bottom - current.top;
        CaptureHostNativeGeometry(host, nativeSize);
        MONITORINFO monitor{sizeof(monitor)};
        Check(GetMonitorInfoW(MonitorFromWindow(host, MONITOR_DEFAULTTONEAREST),
                              &monitor), "monitor work area");
        for (LONG proposedTop : {monitor.rcWork.top + 20,
                                  monitor.rcWork.bottom - 5, monitor.rcWork.top - 200})
        {
            RECT placement = current;
            OffsetRect(&placement, 0, proposedTop - placement.top);
            int height = 0, clientHeight = 0, top = 0;
            Check(CalculateCustomHostWindowHeight(host, true, &height,
                &clientHeight, &placement, &top), "calculate capped host height");
            Check(top >= monitor.rcWork.top && top + height <= monitor.rcWork.bottom,
                  "host fits monitor work area at all tested positions");
            Check(height - clientHeight == nativeSize.cy - client.bottom,
                  "non-client dimensions included in height cap");
        }
        PositionProgressCirclesForHost(host, L"test-initial");
        Check(!ReadHostScrollState(host).failed, "viewport initialized");
        auto state = ReadHostScrollState(host);
        Check(state.scrollBar && IsWindowVisible(state.scrollBar), "overflow scrollbar visible");
        SendMessageW(state.scrollBar, WM_KEYDOWN, VK_DOWN, 0);
        Check(ReadHostScrollState(host).offset > 0, "standard scrollbar keyboard navigation");
        RouteTransferScrollMessage(host, WM_VSCROLL, SB_TOP,
            reinterpret_cast<LPARAM>(state.scrollBar));
        CheckRows(host, glass);

        // A wheel/scrollbar event can precede the posted DPI layout refresh.
        {
            std::lock_guard<std::mutex> lock(g_hostScrollMutex);
            for (auto &entry : g_hostScrollStates)
                if (entry.hostWindow == host)
                {
                    entry.dpi = GetDpiForWindow(host) * 3 / 2;
                    entry.offset = 300;
                }
        }
        TransferViewport beforeDpiInput{};
        Check(GetTransferViewport(host, &beforeDpiInput), "DPI input viewport");
        int expectedOffset = std::min<int>(
            beforeDpiInput.offset + ScaleForDpi(24, beforeDpiInput.dpi),
            beforeDpiInput.contentHeight - beforeDpiInput.bounds.bottom);
        Check(RouteTransferScrollMessage(host, WM_VSCROLL, SB_LINEDOWN,
            reinterpret_cast<LPARAM>(state.scrollBar)), "input before DPI refresh");
        TransferViewport afterDpiInput{};
        Check(GetTransferViewport(host, &afterDpiInput) &&
              afterDpiInput.offset == expectedOffset &&
              ReadHostScrollState(host).dpi == afterDpiInput.dpi,
              "input offset is converted exactly once across DPI changes");
        RouteTransferScrollMessage(host, WM_VSCROLL, SB_TOP,
            reinterpret_cast<LPARAM>(state.scrollBar));
        if (glass)
            CheckPaintClipping(host);

        // Synthetic wheel input exercises accumulation and modifier handling.
        POINT wheelPoint{10, 10};
        ClientToScreen(host, &wheelPoint);
        LPARAM wheelPosition = MAKELPARAM(wheelPoint.x, wheelPoint.y);
        Check(RouteTransferScrollMessage(host, WM_MOUSEWHEEL,
            MAKEWPARAM(0, -60), wheelPosition), "high-resolution wheel input handled");
        Check(ReadHostScrollState(host).wheelRemainder == -60,
              "partial wheel delta retained per host");
        Check(RouteTransferScrollMessage(host, WM_MOUSEWHEEL,
            MAKEWPARAM(0, -60), wheelPosition), "second partial wheel delta handled");
        UINT wheelLines = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &wheelLines, 0);
        Check(ReadHostScrollState(host).wheelRemainder == 0 &&
              (wheelLines == 0 || ReadHostScrollState(host).offset > 0),
              "wheel detent completed");
        Check(!RouteTransferScrollMessage(host, WM_MOUSEWHEEL,
            MAKEWPARAM(MK_CONTROL, 120), wheelPosition), "modified wheel input left to Explorer");
        Check(!RouteTransferScrollMessage(host, WM_VSCROLL, SB_BOTTOM, 0),
              "native Explorer scrollbar messages not consumed");
        RECT footerBefore{}, footerAfter{};
        GetWindowRect(GetFooterOverlayWindow(host), &footerBefore);
        Check(RouteTransferScrollMessage(host, WM_VSCROLL, SB_BOTTOM,
            reinterpret_cast<LPARAM>(state.scrollBar)), "own scrollbar input handled");
        Check(ReadHostScrollState(host).offset > 0, "scroll reaches later transfers");
        GetWindowRect(GetFooterOverlayWindow(host), &footerAfter);
        Check(EqualRect(&footerBefore, &footerAfter), "footer stays fixed while scrolling");
        CheckRows(host, glass);

        // Addition and removal both happen while the host is scrolled.
        TransferViewport orderedRows{};
        Check(GetTransferViewport(host, &orderedRows), "capture original tile order");
        auto originalOrder = orderedRows.tiles;
        AddRow(host, identityBase + 10);
        PositionProgressCirclesForHost(host, L"test-add");
        Check(GetTransferViewport(host, &orderedRows) &&
              orderedRows.tiles.size() == originalOrder.size() + 1 &&
              std::equal(originalOrder.begin(), originalOrder.end(), orderedRows.tiles.begin()),
              "adding a transfer preserves every existing row's order");
        CheckRows(host, glass);
        for (auto &summary : g_transferSummaries)
            summary.expanded = false;
        exerciseResizeReentry = true;
        nestedResizeCalls = 0;
        Check(ResizeOperationStatusWindowForMode(host, false, 0), "compact mode resize");
        exerciseResizeReentry = false;
        Check(nestedResizeCalls > 0, "synchronous resize callbacks exercised");
        PositionProgressCirclesForHost(host, L"test-compact");
        CheckRows(host, glass);
        for (auto &summary : g_transferSummaries)
            summary.expanded = true;
        Check(ResizeOperationStatusWindowForMode(host, true, 0), "expanded mode resize");
        PositionProgressCirclesForHost(host, L"test-expand");
        CheckRows(host, glass);
        RemoveTransferSummary(reinterpret_cast<OperationTileElement *>(
            static_cast<ULONG_PTR>(identityBase)));
        DestroyProgressCircle(reinterpret_cast<OperationTileElement *>(
            static_cast<ULONG_PTR>(identityBase)));
        PositionProgressCirclesForHost(host, L"test-remove-leading");
        Check(GetTransferViewport(host, &orderedRows) &&
              orderedRows.tiles.size() == originalOrder.size() &&
              std::equal(originalOrder.begin() + 1, originalOrder.end(), orderedRows.tiles.begin()),
              "removing a leading transfer preserves surviving row order");
        CheckRows(host, glass);

        const int beforeShrink = ReadHostScrollState(host).offset;
        while (GetRegisteredTileCountForHost(host) > 2)
        {
            auto *tile = g_circles.front().tile;
            RemoveTransferSummary(tile);
            DestroyProgressCircle(tile);
        }
        PositionProgressCirclesForHost(host, L"test-shrink");
        // Two expanded rows can still exceed the available work area. Check
        // the capped host before giving this off-screen fixture enough room.
        Check(GetWindowRect(host, &current) && GetClientRect(host, &client),
              "measure two-row host");
        const UINT dpi = GetDpiForWindow(host);
        const int fitHeight = 2 * ScaleForDpi(kExpandedRegularTileHeight, dpi) +
                              ScaleForDpi(kDisplayModeFooterReserveHeight, dpi);
        const int overflow = fitHeight - client.bottom;
        if (overflow > 0)
        {
            Check(current.bottom == monitor.rcWork.bottom &&
                  ReadHostScrollState(host).offset == std::min(beforeShrink, overflow) &&
                  IsWindowVisible(ReadHostScrollState(host).scrollBar),
                  "work-area cap preserves scrolling and clamps the offset");
            CheckRows(host, glass);
            Check(SetWindowPos(host, nullptr, 0, 0, current.right - current.left,
                               current.bottom - current.top + overflow,
                               SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE),
                  "fit both expanded rows in the isolated host");
            PositionProgressCirclesForHost(host, L"test-shrink-fit");
        }
        Check(GetClientRect(host, &client) && client.bottom == fitHeight,
              "two-row fixture fits the full scaled content");
        Check(ReadHostScrollState(host).offset == 0, "shrinking content resets offset");
        Check(!IsWindowVisible(ReadHostScrollState(host).scrollBar), "fitting content hides scrollbar");

        // Simulate loss of the required control: custom content must give way
        // to the native UI rather than remain clipped and inaccessible.
        for (unsigned i = 11; i < 20; ++i)
            AddRow(host, identityBase + i);
        PositionProgressCirclesForHost(host, L"test-grow");
        state = ReadHostScrollState(host);
        Check(IsWindow(state.scrollBar), "scrollbar retained for renewed overflow");
        if (glass)
        {
            Check(SetWindowSubclass(state.scrollBar, TestScrollBarSubclass, 1, 0),
                  "test-only reentrant failure callback");
            failDuringScrollUpdate = true;
        }
        else
        {
            DestroyWindow(state.scrollBar);
        }
        Check(!UpdateHostTransferViewport(host) && ReadHostScrollState(host).failed,
              "lost scrollbar or reentrant failure cannot publish a ready viewport");
        Check(ReadHostScrollState(host).offset == 0 &&
              !IsWindowVisible(ReadHostScrollState(host).scrollBar),
              "native fallback retains reset offset and hidden scrollbar");
        for (auto const &row : g_circles)
            Check(!(GetWindowLongPtrW(row.infoWindow, GWL_STYLE) & WS_VISIBLE),
                  "fallback hides every custom row");
        while (GetRegisteredTileCountForHost(host))
        {
            auto *tile = g_circles.front().tile;
            RemoveTransferSummary(tile);
            DestroyProgressCircle(tile);
        }
        Check(!ReadHostScrollState(host).scrollBar, "last transfer releases scrollbar");
        Check(!GetFooterOverlayWindow(host), "last transfer releases footer");
        Check(DestroyProgressCirclesForHost(host), "host cleanup succeeds");
        ForgetHostTransferViewport(host);
        ForgetHostNativeGeometry(host);
        DestroyWindow(host);
    }

    void CheckIndependentHostsAndCompletion()
    {
        HWND hosts[2]{};
        g_settings.preset = L"blueDark";
        for (int h = 0; h < 2; ++h)
        {
            hosts[h] = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                L"STATIC", L"", WS_OVERLAPPEDWINDOW,
                GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 2000,
                20, 570, 700, nullptr, nullptr, g_circleClassInstance, nullptr);
            Check(hosts[h] != nullptr, "create second independent host");
            ShowWindow(hosts[h], SW_SHOWNOACTIVATE);
            for (unsigned i = 0; i < 10; ++i)
                AddRow(hosts[h], 300 + h * 100 + i);
            PositionProgressCirclesForHost(hosts[h], L"test-independent");
        }
        auto state = ReadHostScrollState(hosts[0]);
        Check(RouteTransferScrollMessage(hosts[0], WM_VSCROLL, SB_BOTTOM,
            reinterpret_cast<LPARAM>(state.scrollBar)), "scroll first independent host");
        Check(ReadHostScrollState(hosts[0]).offset > 0 &&
              ReadHostScrollState(hosts[1]).offset == 0,
              "two active hosts never share offsets");
        for (int h = 0; h < 2; ++h)
        {
            if (h == 1)
            {
                auto retiringState = ReadHostScrollState(hosts[h]);
                Check(SetWindowSubclass(retiringState.scrollBar, TestScrollBarSubclass, 1, 0),
                      "test-only registry retirement callback");
                retireDuringScrollUpdate = true;
                Check(!UpdateHostTransferViewport(hosts[h]) &&
                      !ReadHostScrollState(hosts[h]).scrollBar &&
                      !IsWindow(retiringState.scrollBar),
                      "retired host update cannot leave an orphan scrollbar or recreate state");
            }
            while (GetRegisteredTileCountForHost(hosts[h]))
            {
                auto it = std::find_if(g_circles.begin(), g_circles.end(),
                    [&](CircleState const &row) { return row.hostWindow == hosts[h]; });
                auto *tile = it->tile;
                RemoveTransferSummary(tile);
                DestroyProgressCircle(tile);
            }
            Check(!ReadHostScrollState(hosts[h]).scrollBar &&
                  !GetFooterOverlayWindow(hosts[h]), "normal completion releases all viewport HWNDs");
            Check(DestroyProgressCirclesForHost(hosts[h]), "independent host cleanup");
            ForgetHostTransferViewport(hosts[h]);
            ForgetHostNativeGeometry(hosts[h]);
            DestroyWindow(hosts[h]);
        }
        Check(g_hostScrollStates.empty() && g_circles.empty(), "no stale host or row state");
    }

    void CheckInnerBorderRendering()
    {
        g_settings = ModSettings{};
        auto &border = g_settings.innerCircleBorder;
        Check(border.style == InnerCircleBorderStyle::Off && border.segments == 5 &&
              border.gap == 14 && border.spacing == 6 && border.rotationPeriod == 12 &&
              border.thickness == 2 && border.opacity == 70, "inner border defaults");
        g_settings.customizationEnabled = true;
        ThemePalette theme{};
        theme.accent = RGB(255, 0, 0);

        for (UINT dpi : {96U, 120U, 144U, 192U})
        {
            auto bounds = GetEmbeddedCircleBounds(dpi);
            float scale = dpi / 96.0f;
            float radius = bounds.Width / 2.0f - ScaleForDpi(kCircleStrokeWidth, dpi) -
                           (border.spacing + border.thickness / 2.0f) * scale;
            int centerX = static_cast<int>(bounds.X + bounds.Width / 2);
            int centerY = static_cast<int>(bounds.Y + bounds.Height / 2);
            int top = static_cast<int>(bounds.Y + bounds.Height / 2 - radius);
            int right = static_cast<int>(bounds.X + bounds.Width / 2 + radius);

            auto render = [&](InnerCircleBorderStyle style, float angle)
            {
                border.style = style;
                Gdiplus::Bitmap canvas(ScaleForDpi(260, dpi), ScaleForDpi(220, dpi), PixelFormat32bppARGB);
                {
                    Gdiplus::Graphics graphics(&canvas);
                    graphics.Clear(Gdiplus::Color::Transparent);
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    DrawEmbeddedProgressCircle(graphics, dpi, 57, theme, ActiveTypography(),
                                               false, false, angle);
                }
                Gdiplus::Color topPixel, rightPixel, mainRingPixel;
                canvas.GetPixel(centerX, top, &topPixel);
                canvas.GetPixel(right, centerY, &rightPixel);
                canvas.GetPixel(centerX, static_cast<int>(bounds.Y + 2 * scale), &mainRingPixel);
                Check(mainRingPixel.GetA() == 255, "main ring stays opaque with every border style");
                return std::pair{topPixel.GetA(), rightPixel.GetA()};
            };

            Check(render(InnerCircleBorderStyle::Off, 0) == std::pair<BYTE, BYTE>{0, 0},
                  "default leaves inner ring area transparent");
            auto solid = render(InnerCircleBorderStyle::Solid, 0);
            Check(solid.first >= 100 && solid.first <= 179 && solid.second >= 100,
                  "solid ring uses configured opacity on the expected DPI-scaled radius");
            auto dashed = render(InnerCircleBorderStyle::Dashed, 0);
            Check(dashed.first == 0 && dashed.second >= 100, "flat dashed arcs leave a gap");
            auto rotated = render(InnerCircleBorderStyle::AnimatedDashed, 18);
            Check(rotated.first >= 100 && rotated.second == 0,
                  "positive rotation moves the preceding gap clockwise");
            g_settings.typography.circlePercentSize = 56;
            Check(render(InnerCircleBorderStyle::Solid, 0).first == 0,
                  "border yields to oversized percentage text");
            g_settings.typography.circlePercentSize = TypographyConfig{}.circlePercentSize;
        }

        Check(std::abs(InnerCircleArcSweep(45, 14, 5, 1) -
                       InnerCircleArcSweep(67.5f, 21, 5, 1.5f)) < 0.001f,
              "proportional DPI scaling preserves the gap angle");
        float clamped = InnerCircleArcSweep(10, 30, 8, 1);
        Check(clamped > 0.0f && clamped < 45.0f, "large gaps retain a positive segment sweep");
        g_settings = ModSettings{};
    }

    void CheckInnerBorderAnimation(bool glass)
    {
        InnerCircleAnimation clock{};
        clock.SetRunning(true, 10000);
        clock.SetRunning(false, 13000);
        Check(clock.AngleAt(19000, 12000) == 90.0f, "inactive elapsed time is excluded");
        clock.SetRunning(true, 19000);
        Check(clock.AngleAt(19000, 12000) == 90.0f &&
              clock.AngleAt(22000, 12000) == 180.0f &&
              clock.AngleAt(28000, 12000) == 0.0f, "resume preserves phase and period");

        HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"",
            WS_OVERLAPPEDWINDOW, GetSystemMetrics(SM_XVIRTUALSCREEN) +
                GetSystemMetrics(SM_CXVIRTUALSCREEN) + 2000, 20, 570, 340,
            nullptr, nullptr, g_circleClassInstance, nullptr);
        Check(host != nullptr, "create isolated border animation host");
        g_settings.customizationEnabled = true;
        g_settings.preset = glass ? L"glass" : L"blueDark";
        UINT dpi = AnimationWindowDpi(host);
        RECT ring = GetEmbeddedCirclePaintBounds(dpi);
        RECT outer{}, client{};
        Check(dpi && GetWindowRect(host, &outer) && GetClientRect(host, &client),
              "measure animation host chrome");
        // Show the first row and half of the second ring. At the bottom,
        // the tail of row one must still be visible, but its ring must not.
        int row = ScaleForDpi(kExpandedRegularTileHeight, dpi);
        int viewportHeight = row + (ring.top + ring.bottom) / 2;
        int height = viewportHeight + ScaleForDpi(kDisplayModeFooterReserveHeight, dpi) + 1;
        Check(SetWindowPos(host, nullptr, 0, 0,
                  ScaleForDpi(570, dpi) + outer.right - outer.left - client.right,
                  height + outer.bottom - outer.top - client.bottom,
                  SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER), "scale animation client");
        ShowWindow(host, SW_SHOWNOACTIVATE);
        AddRow(host, 2000);
        AddRow(host, 2001);
        TransferViewport mapped{};
        Check(GetTransferViewport(host, &mapped) && mapped.dpi == dpi &&
              mapped.rowHeight == row && mapped.bounds.bottom == viewportHeight &&
              row + ring.top < mapped.bounds.bottom && row + ring.bottom > mapped.bounds.bottom,
              "second ring intersects the top viewport before starting either clock");
        std::printf("Animation %s DPI %u (%s): viewport=%ld second ring=[%ld,%ld)\n",
                    glass ? "Glass" : "opaque", dpi, animationTestDpi ? "injected" : "actual",
                    mapped.bounds.bottom, row + ring.top, row + ring.bottom);
        auto &first = g_circles[0];
        auto &second = g_circles[1];
        auto &border = g_settings.innerCircleBorder;
        for (auto mode : {InnerCircleBorderStyle::Off, InnerCircleBorderStyle::Solid,
                          InnerCircleBorderStyle::Dashed})
        {
            border.style = mode;
            PositionProgressCirclesForHost(host, L"test-static-border");
            Check(!first.innerCircleAnimation.running && !second.innerCircleAnimation.running &&
                  !KillTimer(first.infoWindow, kInnerCircleAnimationTimer),
                  "static border modes never create a timer");
        }
        border.style = InnerCircleBorderStyle::AnimatedDashed;
        PositionProgressCirclesForHost(host, L"test-animated-border");
        Check(first.innerCircleAnimation.running && second.innerCircleAnimation.running,
              "visible concurrent rows have independent clocks");
        Check(EqualRect(&ring, &first.innerCircleAnimation.visibleBounds) &&
              IsEmbeddedCircleOnlyPaint(ring, dpi),
              "rotation uses the target circle rectangle and the circle-only paint path");

        SetTilePausedPresentationState(first.tile, true);
        Check(!first.innerCircleAnimation.running && second.innerCircleAnimation.running,
              "pausing one row leaves the other rotating");
        ULONGLONG pausedElapsed = first.innerCircleAnimation.elapsed;
        SendMessageW(first.infoWindow, WM_TIMER, kInnerCircleAnimationTimer, 0);
        Check(!first.innerCircleAnimation.running &&
              first.innerCircleAnimation.elapsed == pausedElapsed, "queued tick cannot restart pause");
        SetTilePausedPresentationState(first.tile, false);
        Check(first.innerCircleAnimation.running &&
              first.innerCircleAnimation.elapsed == pausedElapsed, "resume retains accumulated time");

        auto viewport = ReadHostScrollState(host);
        Check(viewport.scrollBar &&
              RouteTransferScrollMessage(host, WM_VSCROLL, SB_BOTTOM,
                  reinterpret_cast<LPARAM>(viewport.scrollBar)), "scroll the ring out of view");
        Check(GetTransferViewport(host, &mapped) && mapped.offset >= ring.bottom &&
              mapped.offset < row && row + ring.bottom - mapped.offset <= mapped.bounds.bottom,
              "bottom viewport clips only the first ring, leaving its row partially visible");
        Check(!first.innerCircleAnimation.running && second.innerCircleAnimation.running,
              "a fully clipped ring suspends even when its row remains partially visible");
        RouteTransferScrollMessage(host, WM_VSCROLL, SB_TOP,
            reinterpret_cast<LPARAM>(viewport.scrollBar));
        Check(first.innerCircleAnimation.running, "scrolling back resumes rotation");

        ShowWindow(host, SW_HIDE);
        SendMessageW(first.infoWindow, WM_TIMER, kInnerCircleAnimationTimer, 0);
        SendMessageW(second.infoWindow, WM_TIMER, kInnerCircleAnimationTimer, 0);
        ULONGLONG hiddenElapsed = first.innerCircleAnimation.elapsed;
        Check(!first.innerCircleAnimation.running && !second.innerCircleAnimation.running,
              "a hidden host stops both clocks");
        ShowWindow(host, SW_SHOWNOACTIVATE);
        PositionProgressCirclesForHost(host, L"test-restore-border");
        Check(first.innerCircleAnimation.running && second.innerCircleAnimation.running &&
              first.innerCircleAnimation.elapsed == hiddenElapsed,
              "visible host resumes existing phases");

        first.progressPercent = 100;
        SendMessageW(first.infoWindow, kCurrentFileAnimationMessage, 0, 0);
        Check(!first.innerCircleAnimation.running && second.innerCircleAnimation.running &&
              !KillTimer(first.infoWindow, kInnerCircleAnimationTimer), "completed row releases its timer");
        HideCustomPresentationForHost(host);
        Check(!second.innerCircleAnimation.running &&
              !KillTimer(second.infoWindow, kInnerCircleAnimationTimer), "native fallback suspends and kills timer");

        for (OperationTileElement *tile : {first.tile, second.tile})
        {
            RemoveTransferSummary(tile);
            DestroyProgressCircle(tile);
        }
        Check(g_circles.empty(), "border state is released with the transfer windows");
        DestroyWindow(host);
        ForgetHostTransferViewport(host);
        ForgetHostNativeGeometry(host);
        g_settings = ModSettings{};
    }

    bool clampNativeGeometry = false;
    int nativeGeometryClamps = 0;
    constexpr UINT kTestSettleGeometry = WM_APP + 0x400;
    bool lateGeometryClamp = false;
    bool settleGeometryAsynchronously = false;
    bool geometrySettlePosted = false;
    LRESULT CALLBACK GeometryHostProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (clampNativeGeometry && message == WM_WINDOWPOSCHANGING &&
            g_suppressNativeGeometryCaptureHost == window &&
            g_restoringNativeGeometryHost != window)
        {
            // Reproduce the native 26H2 dimensions from the runtime log.
            auto *position = reinterpret_cast<WINDOWPOS *>(lParam);
            position->cx = 463;
            position->cy = 172;
            ++nativeGeometryClamps;
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }
    ATOM WINAPI AnyElementId(PCWSTR) { return 1; }
    DirectUI::Element *__cdecl SameElement(DirectUI::Element *element, unsigned short)
    { return element; }
    DirectUI::Element *__cdecl NoParentElement(DirectUI::Element *) { return nullptr; }
    bool __cdecl VisibleElement(DirectUI::Element *) { return true; }
    HRESULT __cdecl SetVisibleElement(DirectUI::Element *, bool) { return S_OK; }

    LRESULT CALLBACK LateGeometrySubclass(HWND window, UINT message, WPARAM wParam,
                                          LPARAM lParam, UINT_PTR id, DWORD_PTR)
    {
        if (message == kTestSettleGeometry)
        {
            lateGeometryClamp = false;
            RECT current{}, client{};
            GetWindowRect(window, &current);
            GetClientRect(window, &client);
            int height = 0, top = 0;
            Check(CalculateCustomHostWindowHeight(window, false, &height, nullptr,
                                                  nullptr, &top), "asynchronous size target");
            Check(SetWindowPos(window, nullptr, current.left, top,
                ScaleForDpi(570, GetDpiForWindow(window)) +
                    current.right - current.left - client.right,
                height, SWP_NOACTIVATE | SWP_NOZORDER), "queued native geometry completion");
            return 0;
        }
        LRESULT result = DefSubclassProc(window, message, wParam, lParam);
        if (lateGeometryClamp && message == WM_WINDOWPOSCHANGING &&
            g_suppressNativeGeometryCaptureHost == window &&
            g_restoringNativeGeometryHost != window)
        {
            // A later native/subclass stage can still defeat our correction.
            // Exercise bounded deferred verification rather than assuming
            // every successful SetWindowPos has already settled.
            auto *position = reinterpret_cast<WINDOWPOS *>(lParam);
            position->cx = 463;
            position->cy = 172;
            if (settleGeometryAsynchronously && !geometrySettlePosted)
            {
                geometrySettlePosted = true;
                Check(PostMessageW(window, kTestSettleGeometry, 0, 0),
                      "queue asynchronous native resize");
            }
        }
        if (message == WM_NCDESTROY)
            RemoveWindowSubclass(window, LateGeometrySubclass, id);
        return result;
    }

    void CheckNativeGeometryRewrite()
    {
        WNDCLASSW wc{};
        wc.hInstance = g_circleClassInstance;
        wc.lpfnWndProc = GeometryHostProc;
        wc.lpszClassName = L"FileOperationStyler.GeometryRegressionTest";
        Check(RegisterClassW(&wc) != 0, "register geometry regression host");
        for (int scenario : {0, 1, 2})
        {
            HWND host = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName,
                L"57% complete", WS_OVERLAPPEDWINDOW,
                GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) + 2000,
                20, 463, 172, nullptr, nullptr, g_circleClassInstance, nullptr);
            Check(host != nullptr, "create logged native-size host");
            RECT nativeClient{};
            Check(GetClientRect(host, &nativeClient), "capture initial native client size");
            if (GetDpiForWindow(host) == 96)
                Check(nativeClient.right == 447 && nativeClient.bottom == 133,
                      "96-DPI regression uses the exact logged 447x133 native client");
            AddRow(host, 1000);
            auto &summary = g_transferSummaries.back();
            summary.expanded = false;
            summary.deleteLikeKnown = true;
            summary.operationTileRoot = reinterpret_cast<DirectUI::Element *>(summary.tile);
            summary.tileHeaderRoot = summary.operationTileRoot;
            StrToID_Original = AnyElementId;
            Element_FindDescendent_Original = SameElement;
            Element_GetParent_Original = NoParentElement;
            Element_GetVisible_Original = VisibleElement;
            Element_SetVisible_Original = SetVisibleElement;
            Check(SetWindowSubclass(host, OperationStatusWindowSubclassProc,
                kHostWindowSubclassId, 0), "exercise production host subclass");
            WINDOWPOS nativeSize{};
            nativeSize.cx = 463;
            nativeSize.cy = 172;
            CaptureHostNativeGeometry(host, nativeSize);
            lateGeometryClamp = scenario != 0;
            settleGeometryAsynchronously = scenario == 1;
            geometrySettlePosted = false;
            if (scenario != 0)
                Check(SetWindowSubclass(host, LateGeometrySubclass, 42, 0),
                      "exercise late native geometry stage");
            clampNativeGeometry = true;
            nativeGeometryClamps = 0;
            if (scenario != 0)
                Check(PostMessageW(host, g_positionCirclesMessage, 0, 0),
                      "older layout message cannot prematurely verify a newer geometry request");
            bool resized = ResizeOperationStatusWindowForMode(host, false, 0);
            RECT actual{};
            GetClientRect(host, &actual);
            Check(nativeGeometryClamps > 0, "native WINDOWPOS rewrite was exercised");
            if (scenario == 0)
            {
                Check(resized && !ReadHostScrollState(host).failed &&
                      actual.right == ScaleForDpi(570, GetDpiForWindow(host)) &&
                      actual.bottom == ScaleForDpi(200, GetDpiForWindow(host)),
                      "single transfer survives native geometry rewrite and retains styled size");
                Check(std::none_of(g_hostScrollStates.begin(), g_hostScrollStates.end(),
                    [host](HostScrollState const &state) { return state.hostWindow == host; }),
                      "fitting single transfer needs no scroll state initialization");
                PositionProgressCirclesForHost(host, L"test-single-fit");
                Check(GetWindowLongPtrW(g_circles.front().infoWindow, GWL_STYLE) & WS_VISIBLE,
                      "single transfer styled panel is shown");
            }
            else
            {
                Check(!resized && !ReadHostScrollState(host).failed &&
                      ReadHostScrollState(host).geometryPending,
                      "immediate native dimensions defer verification without permanent fallback");
                int nativeAttempts = nativeGeometryClamps;
                MSG message{};
                int dispatched = 0;
                while (PeekMessageW(&message, host, 0, 0, PM_REMOVE))
                {
                    Check(++dispatched < 32, "deferred geometry verification is bounded");
                    DispatchMessageW(&message);
                }
                Check(nativeGeometryClamps == nativeAttempts,
                      "verification never starts a recursive or repeated resize");
                auto completed = ReadHostScrollState(host);
                Check(!completed.geometryPending, "deferred geometry request completed");
                Check(!completed.scrollBar, "fitting single transfer never initializes a scrollbar");
                if (scenario == 1)
                {
                    GetClientRect(host, &actual);
                    Check(!completed.failed && actual.right == ScaleForDpi(570, GetDpiForWindow(host)) &&
                        actual.bottom == ScaleForDpi(200, GetDpiForWindow(host)),
                        "queued native size completion restores the styled single-transfer size");
                    Check(GetWindowLongPtrW(g_circles.front().infoWindow, GWL_STYLE) & WS_VISIBLE,
                          "asynchronous completion shows the styled panel");
                }
                else
                {
                    Check(completed.failed &&
                        !(GetWindowLongPtrW(g_circles.front().infoWindow, GWL_STYLE) & WS_VISIBLE),
                        "persistent mismatch restores native presentation and hides custom panels");
                    GetClientRect(host, &actual);
                    Check(actual.right == nativeClient.right && actual.bottom == nativeClient.bottom,
                          "persistent failure restores the captured logged native dimensions");
                }
            }
            clampNativeGeometry = false;
            RemoveTransferSummary(g_circles.front().tile);
            DestroyWindow(host);
            Check(g_circles.empty() && g_transferSummaries.empty(),
                  "geometry regression host releases all tile registrations");
            StrToID_Original = NoElement;
            Element_FindDescendent_Original = nullptr;
            Element_GetParent_Original = nullptr;
            Element_GetVisible_Original = nullptr;
            Element_SetVisible_Original = nullptr;
        }
        Check(UnregisterClassW(wc.lpszClassName, g_circleClassInstance),
              "release geometry regression host class");
    }
}

int main()
{
    CheckAdaptiveMicaPalette();
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Check(InitializeCommonControlsSubclassApi(), "initialize v6 subclass API");
    Check(InitializeProgressCircleUi(), "initialize custom window classes");
    OperationTileElement_GetProgressHWND_Original = NoProgressWindow;
    StrToID_Original = NoElement;
    CheckHeaderFitting();
    CheckGeometry();
    CheckHost(false, 100);
    CheckHost(true, 200);
    CheckIndependentHostsAndCompletion();
    CheckNativeGeometryRewrite();
    CheckInnerBorderRendering();
    for (UINT dpi : {0U, 96U, 120U, 144U, 192U})
    {
        animationTestDpi = dpi;
        CheckInnerBorderAnimation(false);
        CheckInnerBorderAnimation(true);
    }
    animationTestDpi = 0;
    ShutdownProgressCircleUi();
    ShutdownDwmApi();
    ShutdownCommonControlsSubclassApi();
    std::printf("PASS: %d viewport checks\n", checks);
}
