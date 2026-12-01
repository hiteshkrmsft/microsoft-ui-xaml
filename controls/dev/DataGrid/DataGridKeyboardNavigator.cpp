// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridColumnHeader.h"
#include "DataGridKeyboardNavigator.h"

DataGridKeyboardNavigator::DataGridKeyboardNavigator(DataGrid& owner)
    : m_owner(owner)
{
}

winrt::VirtualKey DataGridKeyboardNavigator::MapForFlowDirection(winrt::VirtualKey key, winrt::FlowDirection flowDirection) noexcept
{
    // B-26, B-53: Left and Right follow the visual direction, so in RTL Left moves to the next logical column.
    if (flowDirection != winrt::FlowDirection::RightToLeft)
    {
        return key;
    }

    switch (key)
    {
    case winrt::VirtualKey::Left:
        return winrt::VirtualKey::Right;
    case winrt::VirtualKey::Right:
        return winrt::VirtualKey::Left;
    default:
        return key;
    }
}

winrt::VirtualKey DataGridKeyboardNavigator::MapGamepad(winrt::VirtualKey key) noexcept
{
    // B-58: the D-pad moves like the arrows.
    switch (key)
    {
    case winrt::VirtualKey::GamepadDPadUp:
        return winrt::VirtualKey::Up;
    case winrt::VirtualKey::GamepadDPadDown:
        return winrt::VirtualKey::Down;
    case winrt::VirtualKey::GamepadDPadLeft:
        return winrt::VirtualKey::Left;
    case winrt::VirtualKey::GamepadDPadRight:
        return winrt::VirtualKey::Right;
    default:
        return key;
    }
}

bool DataGridKeyboardNavigator::HandleKey(winrt::KeyRoutedEventArgs const& args)
{
    if (!m_owner.IsEnabled())
    {
        return false;
    }

    const auto rawKey = args.Key();
    // Alt+Left/Right belong to the header resize (B-07); every other Alt chord is the app's.
    if (args.KeyStatus().IsMenuKeyDown || DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Menu))
    {
        return false;
    }

    const bool isControlDown = DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control);
    const bool isShiftDown = DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Shift);

    if (rawKey == winrt::VirtualKey::Tab)
    {
        // B-25: the grid is one tab stop; one Tab or Shift+Tab leaves it from any cell, row or header.
        return !isControlDown && m_owner.TryMoveFocusOutOfGrid(isShiftDown);
    }

    auto const source = args.OriginalSource().try_as<winrt::DependencyObject>();
    int32_t rowIndex = -1;
    int32_t columnIndex = -1;
    bool isHeader = false;
    if (!source || !m_owner.LocateFocusTarget(source, rowIndex, columnIndex, isHeader))
    {
        return false;
    }

    const auto mappedKey = MapGamepad(rawKey);
    const bool isGamepad = mappedKey != rawKey || rawKey == winrt::VirtualKey::GamepadA;
    const auto key = MapForFlowDirection(mappedKey, m_owner.FlowDirection());

    if (isHeader)
    {
        // Enter, Space and GamepadA on a header stay with its Button: they sort (B-15, B-58).
        return HandleHeaderKey(key, columnIndex, isControlDown, isGamepad);
    }

    if (rawKey == winrt::VirtualKey::GamepadA)
    {
        // B-58: A selects the focused row or cell like Space.
        m_owner.SelectFromKeyboard(rowIndex, columnIndex >= 0 ? columnIndex : m_currentColumn, isControlDown);
        return true;
    }

    return HandleBodyKey(key, rowIndex, columnIndex, isControlDown, isShiftDown, isGamepad);
}

bool DataGridKeyboardNavigator::HandleHeaderKey(winrt::VirtualKey key, int32_t columnIndex, bool isControlDown, bool isGamepad)
{
    const auto columnCount = static_cast<int32_t>(m_owner.Columns().Size());
    if (columnCount == 0)
    {
        return false;
    }

    int32_t target = columnIndex;
    switch (key)
    {
    case winrt::VirtualKey::Left:
        target = isControlDown ? 0 : columnIndex - 1;
        break;
    case winrt::VirtualKey::Right:
        target = isControlDown ? columnCount - 1 : columnIndex + 1;
        break;
    case winrt::VirtualKey::Home:
        target = 0;
        break;
    case winrt::VirtualKey::End:
        target = columnCount - 1;
        break;
    case winrt::VirtualKey::Down:
        // B-31: Down from a header enters the first row in that column.
        if (m_owner.DisplayRowCount() > 0 && MoveTo(0, columnIndex))
        {
            return true;
        }
        return !isGamepad;
    default:
        // Up bubbles so XY focus can leave the grid above the header row (B-58).
        return false;
    }

    if (target < 0 || target >= columnCount || target == columnIndex)
    {
        // Keyboard focus never wraps or leaves at an edge (B-26); the D-pad lets XY focus take over.
        return !isGamepad;
    }

    MoveToHeader(target);
    return true;
}

bool DataGridKeyboardNavigator::HandleBodyKey(
    winrt::VirtualKey key,
    int32_t rowIndex,
    int32_t columnIndex,
    bool isControlDown,
    bool isShiftDown,
    bool isGamepad)
{
    const int32_t rowCount = m_owner.DisplayRowCount();
    const auto columnCount = static_cast<int32_t>(m_owner.Columns().Size());
    if (rowCount == 0 || columnCount == 0 || rowIndex < 0 || rowIndex >= rowCount)
    {
        return false;
    }

    // Focus on the row itself (pointer or UIA) navigates from the current column.
    const bool isRowLevel = columnIndex < 0;
    if (isRowLevel)
    {
        columnIndex = std::clamp(m_currentColumn, 0, columnCount - 1);
    }

    const int32_t lastRow = rowCount - 1;
    const int32_t lastColumn = columnCount - 1;
    int32_t targetRow = rowIndex;
    int32_t targetColumn = columnIndex;
    switch (key)
    {
    case winrt::VirtualKey::Up:
        if (isControlDown)
        {
            targetRow = 0;
        }
        else if (rowIndex == 0 && !isShiftDown)
        {
            // B-31: Up on row 0 reaches the header of the same column.
            if (MoveToHeader(columnIndex))
            {
                return true;
            }
            return !isGamepad;
        }
        else
        {
            targetRow = rowIndex - 1;
        }
        break;
    case winrt::VirtualKey::Down:
        targetRow = isControlDown ? lastRow : rowIndex + 1;
        break;
    case winrt::VirtualKey::Left:
        targetColumn = isControlDown ? 0 : columnIndex - 1;
        break;
    case winrt::VirtualKey::Right:
        targetColumn = isControlDown ? lastColumn : columnIndex + 1;
        break;
    case winrt::VirtualKey::Home:
        targetColumn = 0;
        targetRow = isControlDown ? 0 : rowIndex;
        break;
    case winrt::VirtualKey::End:
        targetColumn = lastColumn;
        targetRow = isControlDown ? lastRow : rowIndex;
        break;
    case winrt::VirtualKey::PageUp:
        targetRow = rowIndex - PageRowCount(rowIndex);
        break;
    case winrt::VirtualKey::PageDown:
        targetRow = rowIndex + PageRowCount(rowIndex);
        break;
    default:
        // Enter, Escape, F2, letters and F-keys bubble to the app (B-33, B-74); Space stays with the row.
        return false;
    }

    const bool isOutside = targetRow < 0 || targetRow > lastRow || targetColumn < 0 || targetColumn > lastColumn;
    targetRow = std::clamp(targetRow, 0, lastRow);
    targetColumn = std::clamp(targetColumn, 0, lastColumn);
    if (targetRow == rowIndex && targetColumn == columnIndex && !isRowLevel)
    {
        // B-26: no move and no wrap at an edge. The D-pad bubbles there so XY focus can leave the grid (B-58).
        return !(isGamepad && isOutside);
    }

    auto const fromItem = m_owner.DisplayItemAt(rowIndex);
    if (MoveTo(targetRow, targetColumn))
    {
        ApplySelectionForMove(fromItem, columnIndex, targetRow, targetColumn, isShiftDown);
    }
    return true;
}

void DataGridKeyboardNavigator::ApplySelectionForMove(
    winrt::IInspectable const& fromItem,
    int32_t fromColumn,
    int32_t toRow,
    int32_t toColumn,
    bool isShiftDown)
{
    const auto mode = m_owner.SelectionMode();
    if (mode == winrt::DataGridSelectionMode::None)
    {
        return;
    }

    auto const columns = m_owner.Columns();
    auto const toItem = m_owner.DisplayItemAt(toRow);
    if (!toItem || toColumn < 0 || toColumn >= static_cast<int32_t>(columns.Size()))
    {
        return;
    }

    const bool isCellUnit = m_owner.SelectionUnit() == winrt::DataGridSelectionUnit::Cell;
    auto& selection = m_owner.SelectionController();
    auto const toColumnObject = columns.GetAt(static_cast<uint32_t>(toColumn));

    // B-26: in Single the selection follows focus, and Shift behaves like a plain move (B-30).
    if (mode == winrt::DataGridSelectionMode::Single)
    {
        m_owner.SelectFromKeyboard(toRow, toColumn, false /* toggle */);
        return;
    }

    if (!isShiftDown)
    {
        // Extended: focus moves without selecting; the next Shift range starts here (B-29, B-30).
        selection.SetAnchor(toItem, isCellUnit ? toColumnObject : winrt::DataGridColumn{ nullptr });
        return;
    }

    if (!selection.HasAnchor() && fromItem)
    {
        winrt::DataGridColumn fromColumnObject{ nullptr };
        if (isCellUnit && fromColumn >= 0 && fromColumn < static_cast<int32_t>(columns.Size()))
        {
            fromColumnObject = columns.GetAt(static_cast<uint32_t>(fromColumn));
        }
        selection.SetAnchor(fromItem, fromColumnObject);
    }

    // The SelectionChanged handler runs inside; nothing below reads state it may have changed.
    if (isCellUnit)
    {
        selection.SelectCell(toItem, toColumnObject, false /* toggle */, true /* range */);
    }
    else
    {
        selection.SelectRow(toItem, false /* toggle */, true /* range */);
    }
}

int32_t DataGridKeyboardNavigator::PageRowCount(int32_t rowIndex) const
{
    // B-28: one viewport of fully visible rows, so the first Page Down from the top lands on the last visible row.
    const double rowHeight = m_owner.RowHeightAt(rowIndex);
    const double viewportHeight = m_owner.RowsViewportHeight();
    if (!(rowHeight > 0.0) || !(viewportHeight > rowHeight))
    {
        return 1;
    }

    return std::max(1, static_cast<int32_t>(std::floor(viewportHeight / rowHeight)) - 1);
}

bool DataGridKeyboardNavigator::MoveTo(int32_t rowIndex, int32_t columnIndex)
{
    auto const cell = m_owner.RealizeCell(rowIndex, columnIndex, true /* bringIntoView */);
    if (!cell)
    {
        return false;
    }

    m_currentItem = m_owner.DisplayItemAt(rowIndex);
    m_currentRow = rowIndex;
    m_currentColumn = columnIndex;
    m_isCurrentHeader = false;
    return cell.Focus(winrt::FocusState::Keyboard);
}

bool DataGridKeyboardNavigator::MoveToHeader(int32_t columnIndex)
{
    auto const header = m_owner.ColumnHeaderElement(columnIndex);
    if (!header)
    {
        return false;
    }

    m_currentColumn = columnIndex;
    m_isCurrentHeader = true;
    return header.Focus(winrt::FocusState::Keyboard);
}

bool DataGridKeyboardNavigator::FocusCurrent()
{
    auto const target = EntryTarget();
    return target && target.Focus(winrt::FocusState::Keyboard);
}

winrt::UIElement DataGridKeyboardNavigator::EntryTarget()
{
    const auto columnCount = static_cast<int32_t>(m_owner.Columns().Size());
    if (columnCount == 0)
    {
        return nullptr;
    }

    const int32_t column = std::clamp(m_currentColumn, 0, columnCount - 1);
    const int32_t rowCount = m_owner.DisplayRowCount();
    // B-23: with no rows the first header takes focus; a header that was focused last gets it back.
    if (m_isCurrentHeader || rowCount == 0)
    {
        auto header = m_owner.ColumnHeaderElement(rowCount == 0 ? 0 : column);
        if (header || rowCount == 0)
        {
            return header;
        }
    }

    // B-24: the last focused cell by item identity; an item that left the source falls back to its old index.
    int32_t row = m_currentItem ? m_owner.DisplayIndexOf(m_currentItem) : -1;
    if (row < 0)
    {
        row = std::clamp(m_currentRow, 0, rowCount - 1);
    }

    return m_owner.RealizeCell(row, column, true /* bringIntoView */);
}

void DataGridKeyboardNavigator::OnGettingFocus(winrt::GettingFocusEventArgs const& args)
{
    auto newFocus = args.NewFocusedElement();
    if (!newFocus || args.Cancel())
    {
        return;
    }

    // A source reset or removal clears rows one by one, and ItemsRepeater hands focus to the next realized row each
    // time. Remembering those rows would make Tab entry land on the last cleared row instead of the user's cell (B-24).
    if (args.Direction() == winrt::FocusNavigationDirection::None &&
        m_owner.IsRepeaterFocusRescue(args.OldFocusedElement(), newFocus))
    {
        return;
    }

    // Tab, Shift+Tab and XY/gamepad entry from outside the grid; pointer, programmatic and UIA focus keep their target.
    if (args.Direction() != winrt::FocusNavigationDirection::None &&
        m_owner.IsWithinGrid(newFocus) &&
        !m_owner.IsWithinGrid(args.OldFocusedElement()))
    {
        if (auto const target = EntryTarget(); target && target != newFocus && args.TrySetNewFocusedElement(target))
        {
            newFocus = target;
        }
    }

    Remember(newFocus);
}

void DataGridKeyboardNavigator::Remember(winrt::DependencyObject const& element)
{
    int32_t rowIndex = -1;
    int32_t columnIndex = -1;
    bool isHeader = false;
    if (!m_owner.LocateFocusTarget(element, rowIndex, columnIndex, isHeader))
    {
        return;
    }

    if (isHeader)
    {
        m_currentColumn = columnIndex;
        m_isCurrentHeader = true;
        return;
    }

    m_currentItem = m_owner.DisplayItemAt(rowIndex);
    m_currentRow = rowIndex;
    if (columnIndex >= 0)
    {
        m_currentColumn = columnIndex;
    }
    m_isCurrentHeader = false;
}
