// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridColumnHeader.h"

namespace
{
    // A row element is a Button whose content is the [frozen | scrolling] cells Grid.
    winrt::Grid RowCellsPanelOf(const winrt::UIElement& rowElement)
    {
        auto const contentControl = rowElement.try_as<winrt::ContentControl>();
        return contentControl ? contentControl.Content().try_as<winrt::Grid>() : nullptr;
    }

    // Cells carry their column index in Tag (DataGrid::CreateCellElement); the row panel's 64-bit stamp never matches.
    int32_t CellColumnIndexOf(const winrt::IInspectable& element)
    {
        auto const frameworkElement = element ? element.try_as<winrt::FrameworkElement>() : nullptr;
        return frameworkElement ? winrt::unbox_value_or<int32_t>(frameworkElement.Tag(), -1) : -1;
    }

    // The column of the cell that contains `source` inside the row element, else -1 (the row itself, or its chrome).
    int32_t CellColumnIndexWithin(const winrt::IInspectable& source, const winrt::UIElement& row)
    {
        for (auto current = source ? source.try_as<winrt::DependencyObject>() : nullptr;
            current && current != row;
            current = winrt::VisualTreeHelper::GetParent(current))
        {
            const int32_t columnIndex = CellColumnIndexOf(current);
            if (columnIndex >= 0)
            {
                return columnIndex;
            }
        }
        return -1;
    }

    // A cell is a focusable ContentControl around the Border that takes DataGridCellSelectedStyle.
    winrt::FrameworkElement CellVisualOf(const winrt::FrameworkElement& cell)
    {
        auto const contentControl = cell.try_as<winrt::ContentControl>();
        auto const visual = contentControl ? contentControl.Content().try_as<winrt::Border>() : nullptr;
        return visual ? visual.as<winrt::FrameworkElement>() : cell;
    }
}

void DataGrid::SelectAll()
{
    m_selectionController.SelectAll();
}

void DataGrid::RaiseSelectionChanged(const winrt::DataGridSelectionChangedEventArgs& args)
{
    // App handler: exceptions propagate to the gesture or call that changed the selection; the selection is already
    // consistent.
    m_selectionChangedEventSource(*this, args);
}

void DataGrid::HookRowSelectionInput(const winrt::Button& rowElement)
{
    m_rowClickRevokers.push_back(rowElement.Click(winrt::auto_revoke, { this, &DataGrid::OnRowClick }));

    // handledEventsToo: the row Button marks its own presses and keys handled. Rows are pooled for the grid's lifetime
    // and never shared, so these capture the grid weakly instead of keeping a revoker per row.
    auto const weakThis = get_weak();
    rowElement.AddHandler(
        winrt::UIElement::PointerPressedEvent(),
        winrt::box_value(winrt::PointerEventHandler(
            [weakThis](winrt::IInspectable const& sender, winrt::PointerRoutedEventArgs const& args)
            {
                if (auto const strongThis = weakThis.get())
                {
                    strongThis->OnRowPointerPressed(sender, args);
                }
            })),
        true /* handledEventsToo */);
    rowElement.AddHandler(
        winrt::UIElement::KeyDownEvent(),
        winrt::box_value(winrt::Microsoft::UI::Xaml::Input::KeyEventHandler(
            [weakThis](winrt::IInspectable const& sender, winrt::KeyRoutedEventArgs const& args)
            {
                if (auto const strongThis = weakThis.get())
                {
                    strongThis->OnRowKeyDown(sender, args);
                }
            })),
        true /* handledEventsToo */);
    // LostFocus has no RoutedEvent accessor in WinUI, so it is subscribed directly like Click.
    m_rowLostFocusRevokers.push_back(rowElement.LostFocus(winrt::auto_revoke,
        [weakThis](winrt::IInspectable const& sender, winrt::RoutedEventArgs const&)
        {
            if (auto const strongThis = weakThis.get())
            {
                strongThis->OnRowLostFocus(sender);
            }
        }));
}

void DataGrid::OnRowPointerPressed(const winrt::IInspectable& sender, const winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs& args)
{
    auto const row = sender.try_as<winrt::UIElement>();
    const int32_t columnIndex = CellColumnIndexWithin(args.OriginalSource(), row);

    m_pressedRow = nullptr;
    if (row)
    {
        m_pressedRow = winrt::make_weak(row);
    }
    m_pressedColumnIndex = columnIndex;
    m_keySelectedRow = nullptr;
}

void DataGrid::OnRowKeyDown(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args)
{
    m_pressedRow = nullptr;
    m_pressedColumnIndex = -1;

    auto const row = sender.try_as<winrt::UIElement>();
    if (!row || args.Key() != winrt::VirtualKey::Space || DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Menu))
    {
        m_keySelectedRow = nullptr;
        return;
    }

    // B-29: Space selects (Ctrl+Space toggles) on key down and is handled (05-lld.md "Keyboard handling"); the row
    // Button already marked the key handled, so this runs from the handledEventsToo hook. An auto-repeat never
    // re-applies the selection.
    args.Handled(true);
    const bool isRepeat = args.KeyStatus().WasKeyDown;
    m_keySelectedRow = winrt::make_weak(row);
    if (!isRepeat)
    {
        // A focused cell selects its own (row, column); Space on the row itself has no cell.
        SelectFromRow(
            row,
            CellColumnIndexWithin(args.OriginalSource(), row),
            DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control),
            DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Shift));
    }
}

void DataGrid::OnRowLostFocus(const winrt::IInspectable& sender)
{
    // A Space press whose key-up never reaches the row must not swallow that row's next activation.
    if (auto const keySelectedRow = m_keySelectedRow.get(); keySelectedRow && keySelectedRow == sender.try_as<winrt::UIElement>())
    {
        m_keySelectedRow = nullptr;
    }
}

void DataGrid::OnRowClick(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& /*args*/)
{
    auto const row = sender.try_as<winrt::UIElement>();
    if (!row)
    {
        return;
    }

    // The Button's key-up Click for a Space press that OnRowKeyDown already applied.
    auto const keySelectedRow = m_keySelectedRow.get();
    m_keySelectedRow = nullptr;
    if (keySelectedRow && keySelectedRow == row)
    {
        m_pressedRow = nullptr;
        m_pressedColumnIndex = -1;
        return;
    }

    int32_t pressedColumnIndex = -1;
    if (auto const pressedRow = m_pressedRow.get(); pressedRow && pressedRow == row)
    {
        pressedColumnIndex = m_pressedColumnIndex;
    }
    m_pressedRow = nullptr;
    m_pressedColumnIndex = -1;

    // Click, touch tap, pen tap, Enter and UIA Invoke arrive here (B-19, B-60, B-61); a pen barrel press never
    // clicks. Ctrl toggles and Shift extends from the anchor, both in Extended only (B-20, B-21).
    SelectFromRow(
        row,
        pressedColumnIndex,
        DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control),
        DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Shift));
}

void DataGrid::SelectFromRow(const winrt::UIElement& rowElement, int32_t pressedColumnIndex, bool toggle, bool range)
{
    auto const item = RowItemOf(rowElement);
    if (SelectionUnit() == winrt::DataGridSelectionUnit::Cell)
    {
        m_selectionController.SelectCell(item, SelectionColumnFor(pressedColumnIndex), toggle, range);
    }
    else
    {
        m_selectionController.SelectRow(item, toggle, range);
    }
}

winrt::IInspectable DataGrid::RowItemOf(const winrt::UIElement& rowElement)
{
    if (!rowElement)
    {
        return nullptr;
    }

    // The repeater's own view is the source of truth for a realized row: a recycled row's DataContext can still
    // hold its previous item.
    if (auto const repeater = m_rowsRepeater.get())
    {
        const int32_t index = repeater.GetElementIndex(rowElement);
        auto const view = index >= 0 ? repeater.ItemsSourceView() : nullptr;
        if (view && index < view.Count())
        {
            return view.GetAt(index);
        }
    }

    auto const frameworkElement = rowElement.try_as<winrt::FrameworkElement>();
    return frameworkElement ? frameworkElement.DataContext() : nullptr;
}

winrt::DataGridColumn DataGrid::SelectionColumnFor(int32_t pressedColumnIndex)
{
    if (pressedColumnIndex >= 0 && pressedColumnIndex < static_cast<int32_t>(m_columns.Size()))
    {
        if (auto const column = m_columns.GetAt(static_cast<uint32_t>(pressedColumnIndex)))
        {
            return column;
        }
    }

    // A keyboard activation has no pressed cell: keep the anchor column, else the first column. The current cell
    // replaces this once the keyboard navigator exists (05-lld.md increment inc-06).
    if (auto const anchorColumn = m_selectionController.AnchorColumn())
    {
        uint32_t index{};
        if (m_columns.IndexOf(anchorColumn, index))
        {
            return anchorColumn;
        }
    }

    for (auto const& column : m_columns)
    {
        if (column)
        {
            return column;
        }
    }

    return nullptr;
}

bool DataGrid::HandleSelectionKey(const winrt::KeyRoutedEventArgs& args)
{
    // B-22: Ctrl+A selects everything in Extended and is handled; in Single or None it bubbles (05-lld.md "Keyboard
    // handling").
    if (args.Key() != winrt::VirtualKey::A ||
        !DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control) ||
        DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Shift) ||
        DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Menu) ||
        SelectionMode() != winrt::DataGridSelectionMode::Extended)
    {
        return false;
    }

    m_selectionController.SelectAll();
    return true;
}

void DataGrid::OnSelectionApplied()
{
    // Pooled rows are still repeater children; ElementPrepared refreshes them again when they are reused.
    if (auto const repeater = m_rowsRepeater.get())
    {
        const int32_t count = winrt::VisualTreeHelper::GetChildrenCount(repeater);
        for (int32_t index = 0; index < count; ++index)
        {
            if (auto const row = winrt::VisualTreeHelper::GetChild(repeater, index).try_as<winrt::UIElement>())
            {
                UpdateRowSelectionVisual(row);
            }
        }
    }
}

void DataGrid::UpdateRowSelectionVisual(const winrt::UIElement& rowElement)
{
    auto const row = rowElement.try_as<winrt::Control>();
    if (!row)
    {
        return;
    }

    auto const item = RowItemOf(rowElement);
    const bool isCellUnit = SelectionUnit() == winrt::DataGridSelectionUnit::Cell;
    const bool isRowSelected = !isCellUnit && m_selectionController.IsItemSelected(item);
    winrt::VisualStateManager::GoToState(row, isRowSelected ? L"Selected" : L"Unselected", false /* useTransitions */);

    auto const panel = RowCellsPanelOf(rowElement);
    if (!panel)
    {
        return;
    }

    // The selected look is a template style so it follows theme changes; an unselected cell carries no style.
    auto const selectedStyle = m_cellSelectedStyle.get();
    const auto columnCount = static_cast<int32_t>(m_columns.Size());
    for (auto const& panelElement : panel.Children())
    {
        auto const cellsPanel = panelElement.try_as<winrt::Panel>();
        if (!cellsPanel)
        {
            continue;
        }

        for (auto const& cellElement : cellsPanel.Children())
        {
            auto const cellHost = cellElement.try_as<winrt::FrameworkElement>();
            const int32_t columnIndex = CellColumnIndexOf(cellHost);
            if (!cellHost || columnIndex < 0 || columnIndex >= columnCount)
            {
                continue;
            }

            auto const cell = CellVisualOf(cellHost);

            const bool isCellSelected = isCellUnit && selectedStyle &&
                m_selectionController.IsCellSelected(item, m_columns.GetAt(static_cast<uint32_t>(columnIndex)));
            if (isCellSelected)
            {
                if (cell.Style() != selectedStyle)
                {
                    cell.Style(selectedStyle);
                }
            }
            else if (cell.ReadLocalValue(winrt::FrameworkElement::StyleProperty()) != winrt::DependencyProperty::UnsetValue())
            {
                cell.ClearValue(winrt::FrameworkElement::StyleProperty());
            }
        }
    }
}
