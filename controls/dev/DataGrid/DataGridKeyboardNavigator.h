// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

class DataGrid;

// Key table, current cell, Tab/XY entry and exit, RTL and gamepad mapping (05-lld.md "Keyboard handling").
// The current cell is keyed by item identity, so a sort, reset or recycle never retargets it to another row
// (CF-LLD-013); the row index is only a fallback for an item that left the source.
class DataGridKeyboardNavigator
{
public:
    explicit DataGridKeyboardNavigator(DataGrid& owner);

    // Grid PreviewKeyDown, ahead of the row/header Buttons and PART_ScrollViewer. True when the key was consumed.
    bool HandleKey(winrt::KeyRoutedEventArgs const& args);
    // PART_Root GettingFocus: entry from outside lands on the current cell or header (B-23, B-24, B-58); any focused
    // cell or header becomes current.
    void OnGettingFocus(winrt::GettingFocusEventArgs const& args);

    // Realizes, scrolls to and focuses the cell (display row, column); it becomes current.
    bool MoveTo(int32_t rowIndex, int32_t columnIndex);
    bool MoveToHeader(int32_t columnIndex);
    // UIA SetFocus on the grid: the current cell, else the first header when there are no rows.
    bool FocusCurrent();

    static winrt::VirtualKey MapForFlowDirection(winrt::VirtualKey key, winrt::FlowDirection flowDirection) noexcept;
    static winrt::VirtualKey MapGamepad(winrt::VirtualKey key) noexcept;

private:
    bool HandleHeaderKey(winrt::VirtualKey key, int32_t columnIndex, bool isControlDown, bool isGamepad);
    bool HandleBodyKey(winrt::VirtualKey key, int32_t rowIndex, int32_t columnIndex, bool isControlDown, bool isShiftDown, bool isGamepad);
    void ApplySelectionForMove(winrt::IInspectable const& fromItem, int32_t fromColumn, int32_t toRow, int32_t toColumn, bool isShiftDown);
    int32_t PageRowCount(int32_t rowIndex) const;
    winrt::UIElement EntryTarget();
    void Remember(winrt::DependencyObject const& element);

    DataGrid& m_owner;
    winrt::IInspectable m_currentItem{ nullptr };
    int32_t m_currentRow{ 0 };
    int32_t m_currentColumn{ 0 };
    bool m_isCurrentHeader{ false };
};
