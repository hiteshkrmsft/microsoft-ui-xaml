// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

// Column header element. A stock Button stands in for the private DataGridColumnHeader primitive: its Click covers
// mouse, touch and pen taps, Enter/Space and UIA Invoke (B-12, B-15, B-16), and it is focusable for Alt+Left/Right
// resize (B-07). Content is [header text | sort glyph]; the glyph sits in its own column so text never overlaps it.
namespace DataGridColumnHeaderHelpers
{
    inline constexpr double c_keyboardResizeStep{ 8.0 };

    winrt::Button Create(winrt::hstring const& text, int32_t columnIndex, winrt::Style const& style);
    int32_t ColumnIndexOf(winrt::IInspectable const& header);
    void SetText(winrt::FrameworkElement const& header, winrt::hstring const& text);
    // Desired width of the header content, for Auto columns.
    double MeasureContentWidth(winrt::FrameworkElement const& header);
    // Glyph and UIA ItemStatus; priority >= 2 adds the localized sort priority.
    void SetSortState(winrt::FrameworkElement const& header, winrt::SortDirection direction, uint32_t priority);
    // +/- c_keyboardResizeStep for Alt+Right / Alt+Left (mirrored in RTL); 0 when the key is not a resize chord.
    double KeyboardResizeDelta(winrt::VirtualKey key, winrt::FlowDirection flowDirection);
    bool IsKeyDown(winrt::VirtualKey key);
}
