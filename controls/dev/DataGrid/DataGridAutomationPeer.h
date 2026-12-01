// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGrid.h"
#include "DataGridAutomationPeer.g.h"

class DataGridAutomationPeer :
    public ReferenceTracker<DataGridAutomationPeer, winrt::implementation::DataGridAutomationPeerT>
{
public:
    DataGridAutomationPeer(winrt::DataGrid const& owner);

    // IAutomationPeerOverrides
    winrt::IInspectable GetPatternCore(winrt::PatternInterface const& patternInterface);
    hstring GetClassNameCore();
    winrt::AutomationControlType GetAutomationControlTypeCore();
    winrt::IVector<winrt::AutomationPeer> GetChildrenCore();
    // The grid is not a tab stop itself; UIA focus goes to its current cell (B-23).
    bool IsKeyboardFocusableCore();
    void SetFocusCore();

    // IGridProvider
    int32_t RowCount();
    int32_t ColumnCount();
    winrt::IRawElementProviderSimple GetItem(int32_t row, int32_t column);

    // ITableProvider
    winrt::RowOrColumnMajor RowOrColumnMajor();
    winrt::com_array<winrt::IRawElementProviderSimple> GetRowHeaders();
    winrt::com_array<winrt::IRawElementProviderSimple> GetColumnHeaders();

    // ISelectionProvider
    winrt::com_array<winrt::IRawElementProviderSimple> GetSelection();
    bool CanSelectMultiple();
    bool IsSelectionRequired();

    // IScrollProvider
    bool HorizontallyScrollable();
    double HorizontalScrollPercent();
    double HorizontalViewSize();
    bool VerticallyScrollable();
    double VerticalScrollPercent();
    double VerticalViewSize();
    void Scroll(winrt::ScrollAmount const& horizontalAmount, winrt::ScrollAmount const& verticalAmount);
    void SetScrollPercent(double horizontalPercent, double verticalPercent);

    // IItemContainerProvider
    winrt::IRawElementProviderSimple FindItemByProperty(
        winrt::IRawElementProviderSimple const& startAfter,
        winrt::AutomationProperty const& property,
        winrt::IInspectable const& value);

private:
    DataGrid* OwnerImpl();

    // Peer for the column-headers host; cached so the UIA element keeps its identity across walks.
    tracker_ref<winrt::AutomationPeer> m_columnHeadersPeer{ this };
    winrt::weak_ref<winrt::Panel> m_columnHeadersPeerOwner{ nullptr };
};
