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
    return __super::GetPatternCore(patternInterface);
}

hstring DataGridAutomationPeer::GetClassNameCore()
{
    return winrt::hstring_name_of<winrt::DataGrid>();
}

winrt::AutomationControlType DataGridAutomationPeer::GetAutomationControlTypeCore()
{
    return winrt::AutomationControlType::DataGrid;
}

int32_t DataGridAutomationPeer::RowCount()
{
    return 0;
}

int32_t DataGridAutomationPeer::ColumnCount()
{
    return 0;
}

winrt::IRawElementProviderSimple DataGridAutomationPeer::GetItem(int32_t /*row*/, int32_t /*column*/)
{
    return nullptr;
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
