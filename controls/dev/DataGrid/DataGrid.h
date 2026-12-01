// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGrid.g.h"
#include "DataGrid.properties.h"

class DataGrid :
    public ReferenceTracker<DataGrid, winrt::implementation::DataGridT>,
    public DataGridProperties
{
public:
    DataGrid();

    // IFrameworkElementOverrides
    void OnApplyTemplate();
    winrt::Size MeasureOverride(winrt::Size const& availableSize);
    winrt::Size ArrangeOverride(winrt::Size const& finalSize);

    // IUIElementOverrides
    winrt::AutomationPeer OnCreateAutomationPeer();

    // IControlOverrides
    void OnKeyDown(winrt::KeyRoutedEventArgs const& args);

    // Single property-changed callback (MUX_PROPERTY_CHANGED_CALLBACK_METHODNAME in DataGrid.idl).
    void OnPropertyChanged(const winrt::DependencyPropertyChangedEventArgs& args);

    // Non-DP collection properties.
    winrt::IVector<winrt::DataGridColumn> Columns();
    winrt::IVector<winrt::IInspectable> SelectedItems();
    winrt::IVector<winrt::DataGridCellInfo> SelectedCells();

    void SelectAll();

    // V1 has no edit state (api-spec.md): BeginEdit returns false, CommitEdit/CancelEdit return true.
    bool BeginEdit();
    bool CommitEdit();
    bool CancelEdit();

private:
    static constexpr std::wstring_view c_rootName{ L"PART_Root" };
    static constexpr std::wstring_view c_columnHeadersHostName{ L"PART_ColumnHeadersHost" };
    static constexpr std::wstring_view c_columnHeadersPresenterName{ L"PART_ColumnHeadersPresenter" };
    static constexpr std::wstring_view c_scrollViewerName{ L"PART_ScrollViewer" };
    static constexpr std::wstring_view c_rowsRepeaterName{ L"PART_RowsRepeater" };
    static constexpr std::wstring_view c_frozenEdgeDividerName{ L"PART_FrozenEdgeDivider" };

    void UnhookTemplateParts();
    void UpdateVisualState(bool useTransitions);
    void OnIsEnabledChanged(const winrt::IInspectable& sender, const winrt::DependencyPropertyChangedEventArgs& args);
    void OnColumnsVectorChanged(const winrt::IObservableVector<winrt::DataGridColumn>& sender, const winrt::IVectorChangedEventArgs& args);

    winrt::IObservableVector<winrt::DataGridColumn> m_columns{ winrt::single_threaded_observable_vector<winrt::DataGridColumn>() };
    winrt::IObservableVector<winrt::IInspectable> m_selectedItems{ winrt::single_threaded_observable_vector<winrt::IInspectable>() };
    winrt::IObservableVector<winrt::DataGridCellInfo> m_selectedCells{ winrt::single_threaded_observable_vector<winrt::DataGridCellInfo>() };

    // Template parts (05-lld.md "Template part acquisition").
    tracker_ref<winrt::FrameworkElement> m_root{ this };
    tracker_ref<winrt::Border> m_columnHeadersHost{ this };
    tracker_ref<winrt::Panel> m_columnHeadersPresenter{ this };
    tracker_ref<winrt::ScrollViewer> m_scrollViewer{ this };
    tracker_ref<winrt::ItemsRepeater> m_rowsRepeater{ this };
    tracker_ref<winrt::UIElement> m_frozenEdgeDivider{ this };

    // Revokers (05-lld.md "Event subscriptions and lifetime").
    winrt::ItemsSourceView::CollectionChanged_revoker m_itemsSourceViewCollectionChangedRevoker{};
    winrt::SelectionModel::SelectionChanged_revoker m_selectionModelSelectionChangedRevoker{};
    winrt::IObservableVector<winrt::DataGridColumn>::VectorChanged_revoker m_columnsVectorChangedRevoker{};
    winrt::ScrollViewer::ViewChanging_revoker m_scrollViewerViewChangingRevoker{};
    winrt::ScrollViewer::ViewChanged_revoker m_scrollViewerViewChangedRevoker{};
    winrt::ItemsRepeater::ElementPrepared_revoker m_repeaterElementPreparedRevoker{};
    winrt::ItemsRepeater::ElementClearing_revoker m_repeaterElementClearingRevoker{};
    winrt::UIElement::GettingFocus_revoker m_rootGettingFocusRevoker{};
    winrt::FrameworkElement::Loaded_revoker m_loadedRevoker{};
    winrt::FrameworkElement::Unloaded_revoker m_unloadedRevoker{};
    winrt::Control::IsEnabledChanged_revoker m_isEnabledChangedRevoker{};
};
