#pragma once

#include "system.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

inline void drawDistribution(HDC dc, HFONT font, const Statistics& data)
{
    int saved = SaveDC(dc);
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(30, 54, 80));
    auto print = [&](int x, int y, const Text& value) {
        TextOutW(dc, x, y, value.c_str(), static_cast<int>(value.size()));
    };
    if (!data.count) {
        print(30, 60, L"该科目还没有成绩。");
        RestoreDC(dc, saved);
        return;
    }

    print(18, 8, L"成绩分布");
    print(370, 8, L"分数段人数");
    const COLORREF colors[] = {RGB(202,80,67), RGB(224,153,45), RGB(72,154,173),
                               RGB(54,112,191), RGB(27,136,98)};
    const wchar_t* labels[] = {L"<60", L"60–69", L"70–79", L"80–89", L"90–100"};
    const int peak = *std::max_element(data.bins.begin(), data.bins.end());
    int sum = 0;
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    for (int i = 0; i < 5; ++i) {
        const int count = data.bins[i];
        const int y = 45 + 33 * i;
        SetDCBrushColor(dc, colors[i]);
        Rectangle(dc, 196, y + 4, 210, y + 18);
        print(218, y, Text(labels[i]) + L"   " + decimal(count * 100.0 / data.count) + L"%");
        const int x = 375 + 95 * i;
        const int height = count * 140 / peak;
        if (count) {
            const double factor = 6.283185307179586 / data.count;
            const double start = factor * sum, end = factor * (sum + count);
            if (count == data.count) {
                Ellipse(dc, 12, 42, 180, 210);
            } else {
                Pie(dc, 12, 42, 180, 210,
                    96 + std::lround(10000 * std::cos(start)), 126 - std::lround(10000 * std::sin(start)),
                    96 + std::lround(10000 * std::cos(end)), 126 - std::lround(10000 * std::sin(end)));
            }
            Rectangle(dc, x, 200 - height, x + 56, 200);
        }
        sum += count;
        print(x + 16, 176 - height, std::to_wstring(count));
        print(x, 206, labels[i]);
    }
    RestoreDC(dc, saved);
}
