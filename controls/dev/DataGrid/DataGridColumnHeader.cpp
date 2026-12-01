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
        header.Tag(winrt::box_value(columnIndex));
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
        if (!IsKeyDown(winrt::VirtualKey::Menu) || IsKeyDown(winrt::VirtualKey::Control))
        {
            return 0.0;
        }

        double delta = 0.0;
        if (key == winrt::VirtualKey::Right)
        {
            delta = c_keyboardResizeStep;
        }
        else if (key == winrt::VirtualKey::Left)
        {
            delta = -c_keyboardResizeStep;
        }

        // RTL: the trailing edge is on the left, so Alt+Left widens (02-functional-spec.md "Keyboard").
        return flowDirection == winrt::FlowDirection::RightToLeft ? -delta : delta;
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

    const double delta = DataGridColumnHeaderHelpers::KeyboardResizeDelta(args.Key(), FlowDirection());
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
