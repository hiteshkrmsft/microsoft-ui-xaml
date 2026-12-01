// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridAutomationPeer.h"
#include "DataGrid.properties.cpp"

DataGrid::DataGrid()
{
    SetDefaultStyleKey(this);

    m_isEnabledChangedRevoker = IsEnabledChanged(winrt::auto_revoke, { this, &DataGrid::OnIsEnabledChanged });
    m_columnsVectorChangedRevoker = m_columns.VectorChanged(winrt::auto_revoke, { this, &DataGrid::OnColumnsVectorChanged });
}

void DataGrid::UnhookTemplateParts()
{
    m_scrollViewerViewChangingRevoker.revoke();
    m_scrollViewerViewChangedRevoker.revoke();
    m_repeaterElementPreparedRevoker.revoke();
    m_repeaterElementClearingRevoker.revoke();
    m_rootGettingFocusRevoker.revoke();

    m_root.set(nullptr);
    m_columnHeadersHost.set(nullptr);
    m_columnHeadersPresenter.set(nullptr);
    m_scrollViewer.set(nullptr);
    m_rowsRepeater.set(nullptr);
    m_frozenEdgeDivider.set(nullptr);
}

void DataGrid::OnApplyTemplate()
{
    UnhookTemplateParts();

    __super::OnApplyTemplate();

    // Every part is optional: a re-templated grid with none of them must still construct and lay out.
    winrt::IControlProtected controlProtected = *this;
    m_root.set(GetTemplateChildT<winrt::FrameworkElement>(c_rootName, controlProtected));
    m_columnHeadersHost.set(GetTemplateChildT<winrt::Border>(c_columnHeadersHostName, controlProtected));
    m_columnHeadersPresenter.set(GetTemplateChildT<winrt::Panel>(c_columnHeadersPresenterName, controlProtected));
    m_scrollViewer.set(GetTemplateChildT<winrt::ScrollViewer>(c_scrollViewerName, controlProtected));
    m_rowsRepeater.set(GetTemplateChildT<winrt::ItemsRepeater>(c_rowsRepeaterName, controlProtected));
    m_frozenEdgeDivider.set(GetTemplateChildT<winrt::UIElement>(c_frozenEdgeDividerName, controlProtected));

    UpdateVisualState(false /* useTransitions */);
}

void DataGrid::UpdateVisualState(bool useTransitions)
{
    winrt::VisualStateManager::GoToState(*this, IsEnabled() ? L"Normal" : L"Disabled", useTransitions);

    const bool hasFrozenColumns = FrozenColumnCount() > 0 && m_columns.Size() > 0;
    winrt::VisualStateManager::GoToState(*this, hasFrozenColumns ? L"FrozenColumns" : L"NoFrozenColumns", useTransitions);
}

void DataGrid::OnIsEnabledChanged(const winrt::IInspectable& /*sender*/, const winrt::DependencyPropertyChangedEventArgs& /*args*/)
{
    UpdateVisualState(true /* useTransitions */);
}

void DataGrid::OnColumnsVectorChanged(const winrt::IObservableVector<winrt::DataGridColumn>& /*sender*/, const winrt::IVectorChangedEventArgs& /*args*/)
{
    UpdateVisualState(true /* useTransitions */);
}

winrt::Size DataGrid::MeasureOverride(winrt::Size const& availableSize)
{
    return __super::MeasureOverride(availableSize);
}

winrt::Size DataGrid::ArrangeOverride(winrt::Size const& finalSize)
{
    return __super::ArrangeOverride(finalSize);
}

winrt::AutomationPeer DataGrid::OnCreateAutomationPeer()
{
    return winrt::make<DataGridAutomationPeer>(*this);
}

void DataGrid::OnKeyDown(winrt::KeyRoutedEventArgs const& args)
{
    __super::OnKeyDown(args);
}

void DataGrid::OnPropertyChanged(const winrt::DependencyPropertyChangedEventArgs& args)
{
    if (args.Property() == s_FrozenColumnCountProperty)
    {
        UpdateVisualState(true /* useTransitions */);
    }
}

winrt::IVector<winrt::DataGridColumn> DataGrid::Columns()
{
    return m_columns;
}

winrt::IVector<winrt::IInspectable> DataGrid::SelectedItems()
{
    return m_selectedItems;
}

winrt::IVector<winrt::DataGridCellInfo> DataGrid::SelectedCells()
{
    return m_selectedCells;
}

void DataGrid::SelectAll()
{
}

bool DataGrid::BeginEdit()
{
    return false;
}

bool DataGrid::CommitEdit()
{
    return true;
}

bool DataGrid::CancelEdit()
{
    return true;
}
