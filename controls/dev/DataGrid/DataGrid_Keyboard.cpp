// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridKeyboardNavigator.h"

namespace
{
    // A row element is a Button whose content is the [frozen | scrolling] cells Grid.
    winrt::Grid CellsPanelOfRow(const winrt::UIElement& rowElement)
    {
        auto const contentControl = rowElement ? rowElement.try_as<winrt::ContentControl>() : nullptr;
        return contentControl ? contentControl.Content().try_as<winrt::Grid>() : nullptr;
    }

    // A focused Hyperlink stands in for the text element that hosts it.
    winrt::DependencyObject VisualOf(const winrt::DependencyObject& element)
    {
        if (auto const textElement = element ? element.try_as<winrt::Microsoft::UI::Xaml::Documents::TextElement>() : nullptr)
        {
            return textElement.ContentStart().VisualParent();
        }
        return element ? element.try_as<winrt::UIElement>() : nullptr;
    }

    bool IsTabStopCandidate(const winrt::DependencyObject& element)
    {
        auto const control = element.try_as<winrt::Control>();
        return control && control.IsTabStop() && control.IsEnabled() && control.Visibility() == winrt::Visibility::Visible;
    }

    // First (or last) tab stop in the subtree, the root included; a focusable container precedes its children.
    winrt::DependencyObject FindTabStopIn(const winrt::DependencyObject& scope, bool reverse)
    {
        if (!reverse && IsTabStopCandidate(scope))
        {
            return scope;
        }

        if (auto const inner = reverse ? winrt::FocusManager::FindLastFocusableElement(scope) : winrt::FocusManager::FindFirstFocusableElement(scope))
        {
            return inner;
        }

        return reverse && IsTabStopCandidate(scope) ? scope : nullptr;
    }
}

void DataGrid::OnPreviewKeyDownHandler(const winrt::IInspectable& /*sender*/, const winrt::KeyRoutedEventArgs& args)
{
    if (!args.Handled() && m_keyboardNavigator.HandleKey(args))
    {
        args.Handled(true);
    }
}

void DataGrid::OnRowCellsKeyDown(const winrt::KeyRoutedEventArgs& args)
{
    m_shieldedKey = winrt::VirtualKey::None;
    if (args.Handled())
    {
        return;
    }

    // B-33: Enter and Escape on a body cell are the app's. The row Button stand-in would click on Enter, so it sees
    // them handled; OnKeyDownAfterDescendants hands them back unhandled before they leave the grid.
    const auto key = args.Key();
    if (key == winrt::VirtualKey::Enter || key == winrt::VirtualKey::Escape)
    {
        m_shieldedKey = key;
        args.Handled(true);
    }
}

void DataGrid::OnKeyDownAfterDescendants(const winrt::IInspectable& /*sender*/, const winrt::KeyRoutedEventArgs& args)
{
    const auto shieldedKey = std::exchange(m_shieldedKey, winrt::VirtualKey::None);
    if (shieldedKey != winrt::VirtualKey::None && shieldedKey == args.Key() && args.Handled())
    {
        args.Handled(false);
    }
}

void DataGrid::OnRootGettingFocus(const winrt::UIElement& /*sender*/, const winrt::GettingFocusEventArgs& args)
{
    m_keyboardNavigator.OnGettingFocus(args);
}

void DataGrid::OnRepeaterElementClearing(const winrt::ItemsRepeater& /*sender*/, const winrt::ItemsRepeaterElementClearingEventArgs& args)
{
    // ViewManager raises this before it recycles the row and, when the row holds focus, focuses the next realized row.
    m_clearingRow = winrt::make_weak(args.Element());
}

bool DataGrid::IsRepeaterFocusRescue(winrt::DependencyObject const& oldFocus, winrt::DependencyObject const& newFocus)
{
    auto const clearingRow = m_clearingRow.get();
    auto const repeater = m_rowsRepeater.get();
    auto const newRow = newFocus ? newFocus.try_as<winrt::UIElement>() : nullptr;
    // The repeater focuses the row container itself, never a cell or header inside it.
    if (!clearingRow || !repeater || !newRow || winrt::VisualTreeHelper::GetParent(newRow) != repeater)
    {
        return false;
    }

    winrt::DependencyObject const row = clearingRow;
    for (auto current = VisualOf(oldFocus); current; current = winrt::VisualTreeHelper::GetParent(current))
    {
        if (current == row)
        {
            return true;
        }
        if (current == repeater)
        {
            return false;
        }
    }
    return false;
}

int32_t DataGrid::DisplayRowCount() const
{
    auto const view = m_rowsView.View();
    return view ? view.Count() : 0;
}

winrt::IInspectable DataGrid::DisplayItemAt(int32_t rowIndex) const
{
    auto const view = m_rowsView.View();
    return view && rowIndex >= 0 && rowIndex < view.Count() ? view.GetAt(rowIndex) : nullptr;
}

int32_t DataGrid::DisplayIndexOf(winrt::IInspectable const& item) const
{
    auto const view = m_rowsView.View();
    return view && item ? view.IndexOf(item) : -1;
}

winrt::FrameworkElement DataGrid::ColumnHeaderElement(int32_t columnIndex) const
{
    return columnIndex >= 0 && static_cast<size_t>(columnIndex) < m_headerElements.size() ?
        m_headerElements[static_cast<size_t>(columnIndex)] :
        nullptr;
}

winrt::UIElement DataGrid::RealizeCell(int32_t rowIndex, int32_t columnIndex, bool bringIntoView)
{
    auto const repeater = m_rowsRepeater.get();
    if (!repeater || !m_isRowsSourceAttached ||
        rowIndex < 0 || rowIndex >= DisplayRowCount() ||
        columnIndex < 0 || columnIndex >= static_cast<int32_t>(m_columns.Size()))
    {
        return nullptr;
    }

    if (bringIntoView)
    {
        EnsureColumnInView(columnIndex);
    }

    auto rowElement = repeater.TryGetElement(rowIndex);
    const bool wasRealized = rowElement != nullptr;
    if (!rowElement)
    {
        // B-27: rows far from the viewport (Ctrl+End, Page) are realized on demand.
        rowElement = repeater.GetOrCreateElement(rowIndex);
    }
    if (!rowElement)
    {
        return nullptr;
    }

    SyncRowElement(rowElement);

    if (bringIntoView && !wasRealized)
    {
        // Vertical only: the target starts at the current horizontal offset, so the frozen block never shifts.
        winrt::BringIntoViewOptions options;
        options.AnimationDesired(false);
        options.TargetRect(winrt::Rect{ static_cast<float>(m_horizontalOffset), 0.0f, 0.0f, 0.0f });
        rowElement.StartBringIntoView(options);
    }

    return FindCellElement(rowElement, columnIndex);
}

winrt::UIElement DataGrid::FindCellElement(const winrt::UIElement& rowElement, int32_t columnIndex) const
{
    auto const row = CellsPanelOfRow(rowElement);
    if (!row)
    {
        return nullptr;
    }

    for (auto const& panelElement : row.Children())
    {
        auto const panel = panelElement.try_as<winrt::Panel>();
        if (!panel)
        {
            continue;
        }

        for (auto const& cell : panel.Children())
        {
            auto const element = cell.try_as<winrt::FrameworkElement>();
            if (element && winrt::unbox_value_or<int32_t>(element.Tag(), -1) == columnIndex)
            {
                return cell;
            }
        }
    }

    return nullptr;
}

void DataGrid::EnsureColumnInView(int32_t columnIndex)
{
    const int32_t frozenCount = EffectiveFrozenColumnCount();
    auto const scrollViewer = m_scrollViewer.get();
    if (columnIndex < frozenCount || !scrollViewer || static_cast<size_t>(columnIndex) >= m_columnLayout.Count())
    {
        return;
    }

    const double viewportWidth = scrollViewer.ViewportWidth();
    if (!(viewportWidth > 0.0))
    {
        return;
    }

    // Scrolling columns are compared in the scrolling panel's coordinates, where the viewport starts at the offset.
    const double frozenWidth = m_columnLayout.FrozenWidth(static_cast<size_t>(frozenCount));
    const double visibleWidth = std::max(0.0, viewportWidth - frozenWidth);
    const double left = m_columnLayout.OffsetOf(static_cast<size_t>(columnIndex)) - frozenWidth;
    const double right = left + m_columnLayout.WidthOf(static_cast<size_t>(columnIndex));

    double target = m_horizontalOffset;
    if (left < target || right - left > visibleWidth)
    {
        target = left;
    }
    else if (right > target + visibleWidth)
    {
        target = right - visibleWidth;
    }
    target = std::clamp(target, 0.0, std::max(0.0, scrollViewer.ScrollableWidth()));

    if (std::abs(target - m_horizontalOffset) >= 0.5)
    {
        scrollViewer.ChangeView(target, nullptr, nullptr, true /* disableAnimation */);
        // Realize the target column now; ViewChanging/ViewChanged confirm the offset later.
        ApplyHorizontalOffset(target);
    }
}

bool DataGrid::LocateFocusTarget(winrt::DependencyObject const& element, int32_t& rowIndex, int32_t& columnIndex, bool& isHeader)
{
    rowIndex = -1;
    columnIndex = -1;
    isHeader = false;

    auto const repeater = m_rowsRepeater.get();
    winrt::DependencyObject const self = *this;
    int32_t cellColumn = -1;
    for (auto current = VisualOf(element); current && current != self; current = winrt::VisualTreeHelper::GetParent(current))
    {
        if (auto const frameworkElement = current.try_as<winrt::FrameworkElement>())
        {
            for (size_t index = 0; index < m_headerElements.size(); ++index)
            {
                if (m_headerElements[index] == frameworkElement)
                {
                    isHeader = true;
                    columnIndex = static_cast<int32_t>(index);
                    return true;
                }
            }

            // A cell is a ContentControl with its column in Tag; the row Button around it is not a cell.
            if (cellColumn < 0 && frameworkElement.try_as<winrt::ContentControl>() && !frameworkElement.try_as<winrt::ButtonBase>())
            {
                cellColumn = winrt::unbox_value_or<int32_t>(frameworkElement.Tag(), -1);
            }
        }

        if (repeater && winrt::VisualTreeHelper::GetParent(current) == repeater)
        {
            auto const rowElement = current.try_as<winrt::UIElement>();
            rowIndex = rowElement ? repeater.GetElementIndex(rowElement) : -1;
            columnIndex = cellColumn;
            return rowIndex >= 0;
        }
    }

    return false;
}

bool DataGrid::IsWithinGrid(winrt::DependencyObject const& element)
{
    winrt::DependencyObject const self = *this;
    for (auto current = VisualOf(element); current; current = winrt::VisualTreeHelper::GetParent(current))
    {
        if (current == self)
        {
            return true;
        }
    }
    return false;
}

bool DataGrid::TryMoveFocusOutOfGrid(bool reverse)
{
    // The next tab stop after (or before) the grid's subtree in tree order. XAML's own Tab walk would visit the
    // row's cells and the row Button stand-in first, so it is not left to the framework.
    winrt::DependencyObject child = *this;
    for (auto parent = winrt::VisualTreeHelper::GetParent(child); parent; child = parent, parent = winrt::VisualTreeHelper::GetParent(parent))
    {
        const int32_t count = winrt::VisualTreeHelper::GetChildrenCount(parent);
        int32_t index = -1;
        for (int32_t candidate = 0; candidate < count; ++candidate)
        {
            if (winrt::VisualTreeHelper::GetChild(parent, candidate) == child)
            {
                index = candidate;
                break;
            }
        }

        if (index >= 0)
        {
            const int32_t step = reverse ? -1 : 1;
            for (int32_t sibling = index + step; sibling >= 0 && sibling < count; sibling += step)
            {
                if (auto const target = FindTabStopIn(winrt::VisualTreeHelper::GetChild(parent, sibling), reverse))
                {
                    return ::SetFocus(target, winrt::FocusState::Keyboard);
                }
            }
        }

        if (reverse && IsTabStopCandidate(parent))
        {
            return ::SetFocus(parent, winrt::FocusState::Keyboard);
        }
    }

    // First or last stop in the window: the framework's Tab wrap applies.
    return false;
}

double DataGrid::RowsViewportHeight() const
{
    auto const scrollViewer = m_scrollViewer.get();
    return scrollViewer ? scrollViewer.ViewportHeight() : 0.0;
}

double DataGrid::RowHeightAt(int32_t rowIndex) const
{
    if (auto const repeater = m_rowsRepeater.get())
    {
        if (auto const row = repeater.TryGetElement(rowIndex).try_as<winrt::FrameworkElement>())
        {
            const double height = row.ActualHeight();
            if (height > 0.0)
            {
                return height;
            }
        }
    }

    return c_rowMinHeight;
}

void DataGrid::SelectFromKeyboard(int32_t rowIndex, int32_t columnIndex, bool toggle)
{
    auto const item = DisplayItemAt(rowIndex);
    if (!item)
    {
        return;
    }

    // SelectionChanged runs app code; it propagates to the key press that caused it.
    if (SelectionUnit() == winrt::DataGridSelectionUnit::Cell)
    {
        m_selectionController.SelectCell(item, SelectionColumnFor(columnIndex), toggle, false /* range */);
    }
    else
    {
        m_selectionController.SelectRow(item, toggle, false /* range */);
    }
}
