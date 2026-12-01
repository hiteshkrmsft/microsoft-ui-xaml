// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridAutomationPeer.h"
#include "DataGridAutomationPeer.properties.cpp"

DataGridAutomationPeer::DataGridAutomationPeer(winrt::DataGrid const& owner)
    : ReferenceTracker(owner)
{
}

winrt::IInspectable DataGridAutomationPeer::GetPatternCore(winrt::PatternInterface const& patternInterface)
{
    // Grid addresses cells for UIA clients and keyboard tests (05-lld.md "Automation peer").
    if (patternInterface == winrt::PatternInterface::Grid)
    {
        return *this;
    }

    return __super::GetPatternCore(patternInterface);
}

DataGrid* DataGridAutomationPeer::OwnerImpl()
{
    auto const grid = Owner().try_as<winrt::DataGrid>();
    return grid ? winrt::get_self<DataGrid>(grid) : nullptr;
}

bool DataGridAutomationPeer::IsKeyboardFocusableCore()
{
    auto const grid = OwnerImpl();
    return grid && grid->IsEnabled() && grid->Columns().Size() > 0;
}

void DataGridAutomationPeer::SetFocusCore()
{
    if (auto const grid = OwnerImpl(); grid && grid->IsEnabled() && grid->KeyboardNavigator().FocusCurrent())
    {
        return;
    }

    __super::SetFocusCore();
}

hstring DataGridAutomationPeer::GetClassNameCore()
{
    return winrt::hstring_name_of<winrt::DataGrid>();
}

winrt::AutomationControlType DataGridAutomationPeer::GetAutomationControlTypeCore()
{
    return winrt::AutomationControlType::DataGrid;
}

winrt::IVector<winrt::AutomationPeer> DataGridAutomationPeer::GetChildrenCore()
{
    auto const grid = Owner().try_as<winrt::DataGrid>();
    auto const gridImpl = grid ? winrt::get_self<DataGrid>(grid) : nullptr;
    auto const headersPresenter = gridImpl ? gridImpl->ColumnHeadersPresenter() : nullptr;
    auto const rowsRepeater = gridImpl ? gridImpl->RowsRepeater() : nullptr;
    if (!headersPresenter || !rowsRepeater)
    {
        return __super::GetChildrenCore();
    }

    // Children are [column headers host, rows host] in that order; the headers panel has no peer of its own.
    if (m_columnHeadersPeerOwner.get() != headersPresenter || !m_columnHeadersPeer.get())
    {
        m_columnHeadersPeer.set(winrt::FrameworkElementAutomationPeer(headersPresenter));
        m_columnHeadersPeerOwner = winrt::make_weak(headersPresenter);
    }

    auto children = winrt::single_threaded_vector<winrt::AutomationPeer>();
    children.Append(m_columnHeadersPeer.get());
    // The rows host is the repeater, not its ScrollViewer, so the host's children are the realized rows.
    if (auto const rowsPeer = winrt::FrameworkElementAutomationPeer::CreatePeerForElement(rowsRepeater))
    {
        children.Append(rowsPeer);
    }

    return children;
}

int32_t DataGridAutomationPeer::RowCount()
{
    auto const grid = OwnerImpl();
    return grid ? grid->DisplayRowCount() : 0;
}

int32_t DataGridAutomationPeer::ColumnCount()
{
    auto const grid = OwnerImpl();
    return grid ? static_cast<int32_t>(grid->Columns().Size()) : 0;
}

winrt::IRawElementProviderSimple DataGridAutomationPeer::GetItem(int32_t row, int32_t column)
{
    auto const grid = OwnerImpl();
    if (!grid)
    {
        return nullptr;
    }

    if (row < 0 || column < 0 || row >= grid->DisplayRowCount() || column >= static_cast<int32_t>(grid->Columns().Size()))
    {
        throw winrt::hresult_invalid_argument();
    }

    // Realizes only the requested row; a scrolling column outside the viewport is brought into view to realize it.
    auto cell = grid->RealizeCell(row, column, false /* bringIntoView */);
    if (!cell)
    {
        cell = grid->RealizeCell(row, column, true /* bringIntoView */);
    }
    if (!cell)
    {
        return nullptr;
    }

    // Cells own their peer, so this is the same element UIA reaches through the row and focus events.
    auto peer = winrt::FrameworkElementAutomationPeer::CreatePeerForElement(cell);
    if (!peer)
    {
        if (auto const element = cell.try_as<winrt::FrameworkElement>())
        {
            peer = winrt::FrameworkElementAutomationPeer(element);
        }
    }

    return peer ? ProviderFromPeer(peer) : nullptr;
}

winrt::RowOrColumnMajor DataGridAutomationPeer::RowOrColumnMajor()
{
    return winrt::RowOrColumnMajor::RowMajor;
}

winrt::com_array<winrt::IRawElementProviderSimple> DataGridAutomationPeer::GetRowHeaders()
{
    return {};
}

winrt::com_array<winrt::IRawElementProviderSimple> DataGridAutomationPeer::GetColumnHeaders()
{
    return {};
}

winrt::com_array<winrt::IRawElementProviderSimple> DataGridAutomationPeer::GetSelection()
{
    return {};
}

bool DataGridAutomationPeer::CanSelectMultiple()
{
    return false;
}

bool DataGridAutomationPeer::IsSelectionRequired()
{
    return false;
}

bool DataGridAutomationPeer::HorizontallyScrollable()
{
    return false;
}

double DataGridAutomationPeer::HorizontalScrollPercent()
{
    return -1.0; // UIA_ScrollPatternNoScroll
}

double DataGridAutomationPeer::HorizontalViewSize()
{
    return 100.0;
}

bool DataGridAutomationPeer::VerticallyScrollable()
{
    return false;
}

double DataGridAutomationPeer::VerticalScrollPercent()
{
    return -1.0; // UIA_ScrollPatternNoScroll
}

double DataGridAutomationPeer::VerticalViewSize()
{
    return 100.0;
}

void DataGridAutomationPeer::Scroll(winrt::ScrollAmount const& /*horizontalAmount*/, winrt::ScrollAmount const& /*verticalAmount*/)
{
}

void DataGridAutomationPeer::SetScrollPercent(double /*horizontalPercent*/, double /*verticalPercent*/)
{
}

winrt::IRawElementProviderSimple DataGridAutomationPeer::FindItemByProperty(
    winrt::IRawElementProviderSimple const& /*startAfter*/,
    winrt::AutomationProperty const& /*property*/,
    winrt::IInspectable const& /*value*/)
{
    return nullptr;
}
