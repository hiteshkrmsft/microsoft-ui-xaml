// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridColumnHeader.h"
#include "ResourceAccessor.h"

namespace
{
    constexpr double c_headerMinHeight{ 32.0 };
    constexpr double c_textHorizontalPadding{ 12.0 };
    constexpr double c_sortGlyphTrailingMargin{ 8.0 };

    constexpr std::wstring_view c_sortedAscendingResource{ L"DataGridSortedAscending" };
    constexpr std::wstring_view c_sortedDescendingResource{ L"DataGridSortedDescending" };
    constexpr std::wstring_view c_sortPriorityFormatResource{ L"DataGridSortPriorityFormat" };

    winrt::Grid ContentOf(winrt::FrameworkElement const& header)
    {
        auto const contentControl = header ? header.try_as<winrt::ContentControl>() : nullptr;
        return contentControl ? contentControl.Content().try_as<winrt::Grid>() : nullptr;
    }

    winrt::hstring LocalizedString(std::wstring_view resourceName)
    {
        // Resource lookup is a platform call (no app code): a host without the Tabular PRI gets no status text
        // rather than a failed sort.
        try
        {
            return ResourceAccessor::GetLocalizedStringResource(resourceName);
        }
        catch (...)
        {
            return {};
        }
    }

    std::wstring ReplaceToken(std::wstring text, std::wstring_view token, std::wstring_view value)
    {
        if (auto const position = text.find(token); position != std::wstring::npos)
        {
            text.replace(position, token.size(), value);
        }
        return text;
    }

    winrt::hstring SortStatus(winrt::SortDirection direction, uint32_t priority)
    {
        winrt::hstring status;
        switch (direction)
        {
        case winrt::SortDirection::Ascending:
            status = LocalizedString(c_sortedAscendingResource);
            break;
        case winrt::SortDirection::Descending:
            status = LocalizedString(c_sortedDescendingResource);
            break;
        default:
            return {};
        }

        if (priority < 2 || status.empty())
        {
            return status;
        }

        auto const format = LocalizedString(c_sortPriorityFormatResource);
        if (format.empty())
        {
            return status;
        }

        auto text = ReplaceToken(std::wstring{ format }, L"{0}", status);
        text = ReplaceToken(std::move(text), L"{1}", std::to_wstring(priority));
        return winrt::hstring{ text };
    }

    winrt::SortIndicatorDirection ToIndicatorDirection(winrt::SortDirection direction)
    {
        switch (direction)
        {
        case winrt::SortDirection::Ascending:
            return winrt::SortIndicatorDirection::Ascending;
        case winrt::SortDirection::Descending:
            return winrt::SortIndicatorDirection::Descending;
        default:
            return winrt::SortIndicatorDirection::None;
        }
    }

    double ResizeDelta(winrt::VirtualKey key, winrt::FlowDirection flowDirection, bool isAltDown, bool isControlDown)
    {
        if (!isAltDown || isControlDown)
        {
            return 0.0;
        }

        double delta = 0.0;
        if (key == winrt::VirtualKey::Right)
        {
            delta = DataGridColumnHeaderHelpers::c_keyboardResizeStep;
        }
        else if (key == winrt::VirtualKey::Left)
        {
            delta = -DataGridColumnHeaderHelpers::c_keyboardResizeStep;
        }

        // RTL: the trailing edge is on the left, so Alt+Left widens (02-functional-spec.md "Keyboard").
        return flowDirection == winrt::FlowDirection::RightToLeft ? -delta : delta;
    }

    // Same width as the TableView gripper (TableViewFallbackMetrics.h); it sits inside the header's trailing edge
    // because the next header would cover any overhang.
    constexpr double c_resizeGripperWidth{ 8.0 };

    // One pointer resize gesture. The column is held weakly with its index so a callback that removes or moves the
    // column mid-drag ends the gesture instead of resizing another column (hld.json re-entrancy table).
    struct ColumnResizeSession
    {
        winrt::weak_ref<winrt::DataGrid> grid{ nullptr };
        winrt::weak_ref<winrt::DataGridColumn> column{ nullptr };
        int32_t columnIndex{ -1 };
        double startWidth{ 0.0 };
        winrt::IInspectable startLocalWidth{ nullptr };
        bool isActive{ false };
        bool didWrite{ false };
    };

    winrt::DataGrid OwningGrid(winrt::DependencyObject const& element)
    {
        for (auto current = element; current; current = winrt::VisualTreeHelper::GetParent(current))
        {
            if (auto const grid = current.try_as<winrt::DataGrid>())
            {
                return grid;
            }
        }
        return nullptr;
    }

    int32_t HeaderColumnIndex(winrt::FrameworkElement const& header)
    {
        return header ? winrt::unbox_value_or<int32_t>(header.Tag(), -1) : -1;
    }

    // B-11: either switch off (or a disabled grid) means no pointer resize and no resize cursor.
    winrt::DataGridColumn ResizableColumn(winrt::DataGrid const& grid, int32_t columnIndex)
    {
        if (!grid || columnIndex < 0 || !grid.IsEnabled() || !grid.CanUserResizeColumns())
        {
            return nullptr;
        }

        auto const columns = grid.Columns();
        if (static_cast<uint32_t>(columnIndex) >= columns.Size())
        {
            return nullptr;
        }

        auto const column = columns.GetAt(static_cast<uint32_t>(columnIndex));
        return column && column.CanUserResize() ? column : nullptr;
    }

    void RefreshGripperAvailability(winrt::ResizeGripper const& gripper, winrt::FrameworkElement const& header)
    {
        if (!gripper || !header)
        {
            return;
        }

        // A disabled gripper drops its resize cursor and lets the press reach the header (sort).
        const bool isResizable = ResizableColumn(OwningGrid(header), HeaderColumnIndex(header)) != nullptr;
        if (gripper.IsEnabled() != isResizable)
        {
            gripper.IsEnabled(isResizable);
        }
    }

    void RestoreColumnWidth(winrt::DataGridColumn const& column, winrt::IInspectable const& localWidth)
    {
        if (!localWidth || localWidth == winrt::DependencyProperty::UnsetValue())
        {
            column.ClearValue(winrt::DataGridColumn::WidthProperty());
        }
        else
        {
            column.SetValue(winrt::DataGridColumn::WidthProperty(), localWidth);
        }
    }

    // Pointer, touch and pen resize (B-06, B-08, B-09): ResizeGripper owns the gesture, capture, cursor and Escape;
    // the header applies its logical delta to the column width, clamped to MinWidth/MaxWidth. App code reached
    // through Width changes propagates its exceptions.
    winrt::ResizeGripper CreateResizeGripper(winrt::FrameworkElement const& header)
    {
        winrt::ResizeGripper gripper;
        gripper.DragOrientation(winrt::Orientation::Horizontal);
        // Focus stays on the header, which owns Alt+Left/Right (B-07).
        gripper.IsTabStop(false);
        winrt::AutomationProperties::SetAccessibilityView(gripper, winrt::AccessibilityView::Raw);
        // Trailing edge; FlowDirection mirrors it to the left side in RTL (B-53).
        gripper.HorizontalAlignment(winrt::HorizontalAlignment::Right);
        gripper.VerticalAlignment(winrt::VerticalAlignment::Stretch);
        gripper.Width(c_resizeGripperWidth);
        winrt::Grid::SetColumnSpan(gripper, 2);

        auto const weakHeader = winrt::make_weak(header);
        auto const weakGripper = winrt::make_weak(gripper);

        gripper.Loaded([weakHeader, weakGripper](auto const&, auto const&)
        {
            auto const strongHeader = weakHeader.get();
            auto const strongGripper = weakGripper.get();
            if (!strongHeader || !strongGripper)
            {
                return;
            }

            // The grid's frame does not move while one of its columns resizes, so deltas stay stable.
            if (auto const grid = OwningGrid(strongHeader))
            {
                strongGripper.ManipulationContainer(grid);
            }
            RefreshGripperAvailability(strongGripper, strongHeader);
        });

        // The resize switches can change at any time; re-evaluate before the pointer reaches the edge.
        header.PointerEntered([weakHeader, weakGripper](auto const&, auto const&)
        {
            RefreshGripperAvailability(weakGripper.get(), weakHeader.get());
        });

        auto const session = std::make_shared<ColumnResizeSession>();

        gripper.DragStarted([weakHeader, session](winrt::ResizeGripper const& sender, winrt::IInspectable const&)
        {
            session->isActive = false;
            session->didWrite = false;

            auto const strongHeader = weakHeader.get();
            auto const grid = strongHeader ? OwningGrid(strongHeader) : nullptr;
            const int32_t columnIndex = HeaderColumnIndex(strongHeader);
            auto const column = ResizableColumn(grid, columnIndex);
            if (!column)
            {
                sender.EndDrag(true /* canceled */);
                return;
            }

            auto const& layout = winrt::get_self<DataGrid>(grid)->ColumnLayout();
            session->grid = winrt::make_weak(grid);
            session->column = winrt::make_weak(column);
            session->columnIndex = columnIndex;
            session->startWidth = static_cast<size_t>(columnIndex) < layout.Count() ?
                layout.WidthOf(static_cast<size_t>(columnIndex)) :
                column.ActualWidth();
            session->startLocalWidth = column.ReadLocalValue(winrt::DataGridColumn::WidthProperty());
            session->isActive = true;
        });

        gripper.DragDelta([session](winrt::ResizeGripper const& sender, winrt::ResizeGripperDragDeltaEventArgs const& args)
        {
            if (!session->isActive)
            {
                return;
            }

            // Re-validated on every step: a Width callback may have removed or moved the column, or switched
            // resizing off, since the previous one.
            auto const grid = session->grid.get();
            auto const column = session->column.get();
            uint32_t index{};
            if (!grid || !column ||
                !grid.Columns().IndexOf(column, index) ||
                static_cast<int32_t>(index) != session->columnIndex ||
                !ResizableColumn(grid, session->columnIndex))
            {
                sender.EndDrag(true /* canceled */);
                return;
            }

            const double minWidth = column.MinWidth();
            const double lower = std::isfinite(minWidth) && minWidth > 0.0 ? minWidth : 0.0;
            // MaxWidth below MinWidth is honoured as MinWidth (05-lld.md "Dependency properties").
            const double upper = std::max(lower, column.MaxWidth());
            const double width = std::clamp(session->startWidth + args.TotalDelta(), lower, upper);

            auto const current = column.Width();
            if (current.GridUnitType != winrt::GridUnitType::Pixel || current.Value != width)
            {
                session->didWrite = true;
                column.Width(winrt::GridLength{ width, winrt::GridUnitType::Pixel });
            }
        });

        // Canceled means the gesture was torn down (Escape, capture lost, palm rejection, header rebuilt): revert.
        gripper.DragCompleted([session](winrt::ResizeGripper const&, winrt::ResizeGripperDragCompletedEventArgs const& args)
        {
            if (!std::exchange(session->isActive, false))
            {
                return;
            }

            auto const column = session->column.get();
            auto const localWidth = std::exchange(session->startLocalWidth, nullptr);
            session->grid = nullptr;
            session->column = nullptr;

            if (args.Canceled() && std::exchange(session->didWrite, false) && column)
            {
                RestoreColumnWidth(column, localWidth);
            }
        });

        return gripper;
    }
}

namespace DataGridColumnHeaderHelpers
{
    winrt::Button Create(winrt::hstring const& text, int32_t columnIndex, winrt::Style const& style)
    {
        winrt::TextBlock textBlock;
        textBlock.Text(text);
        textBlock.Padding(winrt::Thickness{ c_textHorizontalPadding, 0.0, c_textHorizontalPadding, 0.0 });
        textBlock.VerticalAlignment(winrt::VerticalAlignment::Center);
        textBlock.TextTrimming(winrt::TextTrimming::CharacterEllipsis);

        // The glyph carries sort state without colour (B-52); its status is on the header's ItemStatus instead.
        winrt::SortIndicator indicator;
        indicator.Margin(winrt::Thickness{ 0.0, 0.0, c_sortGlyphTrailingMargin, 0.0 });
        indicator.VerticalAlignment(winrt::VerticalAlignment::Center);
        winrt::AutomationProperties::SetAccessibilityView(indicator, winrt::AccessibilityView::Raw);
        winrt::Grid::SetColumn(indicator, 1);

        winrt::Grid content;
        winrt::ColumnDefinition textColumn;
        textColumn.Width(winrt::GridLength{ 1.0, winrt::GridUnitType::Star });
        winrt::ColumnDefinition glyphColumn;
        glyphColumn.Width(winrt::GridLength{ 1.0, winrt::GridUnitType::Auto });
        content.ColumnDefinitions().Append(textColumn);
        content.ColumnDefinitions().Append(glyphColumn);
        content.Children().Append(textBlock);
        content.Children().Append(indicator);

        winrt::Button header;
        if (style)
        {
            header.Style(style);
        }
        header.MinHeight(c_headerMinHeight);
        // Full-height content so the resize gripper covers the whole edge; text and glyph centre themselves.
        header.VerticalContentAlignment(winrt::VerticalAlignment::Stretch);
        header.Tag(winrt::box_value(columnIndex));
        content.Children().Append(CreateResizeGripper(header));
        header.Content(content);
        winrt::AutomationProperties::SetName(header, text);
        return header;
    }

    int32_t ColumnIndexOf(winrt::IInspectable const& header)
    {
        auto const element = header ? header.try_as<winrt::FrameworkElement>() : nullptr;
        return element ? winrt::unbox_value_or<int32_t>(element.Tag(), -1) : -1;
    }

    void SetText(winrt::FrameworkElement const& header, winrt::hstring const& text)
    {
        if (auto const content = ContentOf(header))
        {
            if (auto const textBlock = content.Children().Size() > 0 ? content.Children().GetAt(0).try_as<winrt::TextBlock>() : nullptr)
            {
                textBlock.Text(text);
            }
        }

        if (header)
        {
            winrt::AutomationProperties::SetName(header, text);
        }
    }

    double MeasureContentWidth(winrt::FrameworkElement const& header)
    {
        auto const content = ContentOf(header);
        if (!content)
        {
            return 0.0;
        }

        content.Measure(winrt::Size{ std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity() });
        return content.DesiredSize().Width;
    }

    void SetSortState(winrt::FrameworkElement const& header, winrt::SortDirection direction, uint32_t priority)
    {
        if (!header)
        {
            return;
        }

        if (auto const content = ContentOf(header))
        {
            if (auto const indicator = content.Children().Size() > 1 ? content.Children().GetAt(1).try_as<winrt::SortIndicator>() : nullptr)
            {
                indicator.Direction(ToIndicatorDirection(direction));
            }
        }

        auto const status = SortStatus(direction, priority);
        auto const previous = winrt::AutomationProperties::GetItemStatus(header);
        if (previous == status)
        {
            return;
        }

        winrt::AutomationProperties::SetItemStatus(header, status);
        if (auto const peer = winrt::FrameworkElementAutomationPeer::FromElement(header))
        {
            peer.RaisePropertyChangedEvent(
                winrt::AutomationElementIdentifiers::ItemStatusProperty(),
                winrt::box_value(previous),
                winrt::box_value(status));
        }
    }

    double KeyboardResizeDelta(winrt::VirtualKey key, winrt::FlowDirection flowDirection)
    {
        return ResizeDelta(key, flowDirection, IsKeyDown(winrt::VirtualKey::Menu), IsKeyDown(winrt::VirtualKey::Control));
    }

    bool IsKeyDown(winrt::VirtualKey key)
    {
        return (winrt::InputKeyboardSource::GetKeyStateForCurrentThread(key) & winrt::CoreVirtualKeyStates::Down) ==
            winrt::CoreVirtualKeyStates::Down;
    }
}

void DataGrid::OnColumnHeaderKeyDown(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args)
{
    if (args.Handled())
    {
        return;
    }

    // The event's own Alt state covers injected input whose thread key state lags the WM_SYSKEYDOWN.
    const double delta = ResizeDelta(
        args.Key(),
        FlowDirection(),
        args.KeyStatus().IsMenuKeyDown || DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Menu),
        DataGridColumnHeaderHelpers::IsKeyDown(winrt::VirtualKey::Control));
    if (delta != 0.0 && TryKeyboardResizeColumn(DataGridColumnHeaderHelpers::ColumnIndexOf(sender), delta))
    {
        args.Handled(true);
    }
}

bool DataGrid::TryKeyboardResizeColumn(int32_t columnIndex, double delta)
{
    if (columnIndex < 0 || columnIndex >= static_cast<int32_t>(m_columns.Size()))
    {
        return false;
    }

    // B-11: either switch off means no resize by keys.
    auto const column = m_columns.GetAt(static_cast<uint32_t>(columnIndex));
    if (!column || !CanUserResizeColumns() || !column.CanUserResize())
    {
        return false;
    }

    const double current = static_cast<size_t>(columnIndex) < m_columnLayout.Count() ?
        m_columnLayout.WidthOf(static_cast<size_t>(columnIndex)) :
        column.ActualWidth();
    const double minWidth = column.MinWidth();
    // MaxWidth below MinWidth is honoured as MinWidth (05-lld.md "Dependency properties").
    const double maxWidth = std::max(minWidth, column.MaxWidth());
    const double width = std::clamp(current + delta, minWidth, maxWidth);
    if (width != current)
    {
        column.Width(winrt::GridLength{ width, winrt::GridUnitType::Pixel });
    }

    return true;
}
