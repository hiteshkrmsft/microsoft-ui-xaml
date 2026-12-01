// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

#include "DataGrid.g.h"
#include "DataGrid.properties.h"
#include "DataGridColumnGenerator.h"
#include "DataGridColumnLayout.h"
#include "DataGridKeyboardNavigator.h"
#include "DataGridRowsView.h"
#include "DataGridSelectionController.h"
#include "DataGridSortController.h"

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

    // Internal surface (05-lld.md "Classes and responsibilities").
    uint32_t SourceGeneration() const noexcept { return m_rowsView.Generation(); }
    DataGridRowsView const& RowsView() const noexcept { return m_rowsView; }
    DataGridColumnLayout const& ColumnLayout() const noexcept { return m_columnLayout; }
    DataGridSelectionController& SelectionController() noexcept { return m_selectionController; }
    winrt::Panel ColumnHeadersPresenter() const { return m_columnHeadersPresenter.get(); }
    winrt::ScrollViewer RowsScrollViewer() const { return m_scrollViewer.get(); }
    winrt::ItemsRepeater RowsRepeater() const { return m_rowsRepeater.get(); }

    // Row realization for DataGridRowFactory.
    winrt::UIElement CreateRowElement();
    void SyncRowElement(winrt::UIElement const& rowElement);

    // Sorting (DataGrid_Sorting.cpp), called by DataGridSortController.
    void RaiseSorting(const winrt::DataGridSortingEventArgs& args);
    void OnSortApplied();

    // Selection (DataGrid_Selection.cpp), called by DataGridSelectionController.
    void RaiseSelectionChanged(const winrt::DataGridSelectionChangedEventArgs& args);
    // Refreshes the selection visuals of the realized rows and cells.
    void OnSelectionApplied();

    // Keyboard and focus (DataGrid_Keyboard.cpp), used by DataGridKeyboardNavigator and the automation peer.
    DataGridKeyboardNavigator& KeyboardNavigator() noexcept { return m_keyboardNavigator; }
    int32_t DisplayRowCount() const;
    winrt::IInspectable DisplayItemAt(int32_t rowIndex) const;
    int32_t DisplayIndexOf(winrt::IInspectable const& item) const;
    winrt::FrameworkElement ColumnHeaderElement(int32_t columnIndex) const;
    // The focusable cell element for (display row, column), realizing the row; bringIntoView also scrolls a scrolling
    // column into the viewport so it is realized. Null when out of range or not realizable.
    winrt::UIElement RealizeCell(int32_t rowIndex, int32_t columnIndex, bool bringIntoView);
    // Classifies a focused element: a header (columnIndex), a cell (rowIndex, columnIndex) or a row (rowIndex, -1).
    bool LocateFocusTarget(winrt::DependencyObject const& element, int32_t& rowIndex, int32_t& columnIndex, bool& isHeader);
    bool IsWithinGrid(winrt::DependencyObject const& element);
    // True for a focus move ItemsRepeater makes off a row it is clearing (source reset or removal): it focuses the
    // next realized row container, which is not a cell or header the user chose.
    bool IsRepeaterFocusRescue(winrt::DependencyObject const& oldFocus, winrt::DependencyObject const& newFocus);
    // Focuses the next (or previous) tab stop outside the grid; false when there is none in this window.
    bool TryMoveFocusOutOfGrid(bool reverse);
    double RowsViewportHeight() const;
    double RowHeightAt(int32_t rowIndex) const;
    // Space-like selection of the row or cell at (display row, column); toggle = Ctrl in Extended.
    void SelectFromKeyboard(int32_t rowIndex, int32_t columnIndex, bool toggle);

private:
    static constexpr std::wstring_view c_rootName{ L"PART_Root" };
    static constexpr std::wstring_view c_columnHeadersHostName{ L"PART_ColumnHeadersHost" };
    static constexpr std::wstring_view c_columnHeadersPresenterName{ L"PART_ColumnHeadersPresenter" };
    static constexpr std::wstring_view c_scrollViewerName{ L"PART_ScrollViewer" };
    static constexpr std::wstring_view c_rowsRepeaterName{ L"PART_RowsRepeater" };
    static constexpr std::wstring_view c_frozenEdgeDividerName{ L"PART_FrozenEdgeDivider" };
    // Optional resource in PART_Root.Resources (DataGrid.xaml).
    static constexpr std::wstring_view c_columnHeaderStyleKey{ L"DataGridColumnHeaderStyle" };
    static constexpr std::wstring_view c_rowStyleKey{ L"DataGridRowStyle" };
    static constexpr std::wstring_view c_cellSelectedStyleKey{ L"DataGridCellSelectedStyle" };

    static constexpr double c_rowMinHeight{ 32.0 };
    static constexpr double c_cellHorizontalPadding{ 12.0 };
    static constexpr double c_checkGlyphSize{ 16.0 };

    void UnhookTemplateParts();
    void UpdateVisualState(bool useTransitions);
    void OnIsEnabledChanged(const winrt::IInspectable& sender, const winrt::DependencyPropertyChangedEventArgs& args);
    void OnColumnsVectorChanged(const winrt::IObservableVector<winrt::DataGridColumn>& sender, const winrt::IVectorChangedEventArgs& args);
    void OnColumnPropertyChanged(const winrt::DependencyObject& sender, const winrt::DependencyProperty& property);
    void OnLoaded(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& args);
    void OnUnloaded(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& args);
    void OnItemsSourceViewCollectionChanged(const winrt::IInspectable& sender, const winrt::NotifyCollectionChangedEventArgs& args);
    void OnScrollViewerViewChanging(const winrt::IInspectable& sender, const winrt::ScrollViewerViewChangingEventArgs& args);
    void OnScrollViewerViewChanged(const winrt::IInspectable& sender, const winrt::ScrollViewerViewChangedEventArgs& args);
    void OnRepeaterElementPrepared(const winrt::ItemsRepeater& sender, const winrt::ItemsRepeaterElementPreparedEventArgs& args);
    void OnRepeaterElementClearing(const winrt::ItemsRepeater& sender, const winrt::ItemsRepeaterElementClearingEventArgs& args);

    // Source (05-lld.md "Data flow" 1-2).
    void OnItemsSourceChanged();
    void AttachRowsSource();
    void DetachRowsSource();
    void RegenerateColumns();
    void RemoveGeneratedColumns();

    // Columns, widths and frozen block.
    void OnColumnsChanged();
    void SubscribeToColumns();
    int32_t EffectiveFrozenColumnCount();
    bool ResolveColumnWidths(double availableWidth);
    void UpdateColumnActualWidths();
    double ViewportWidth() const;
    std::pair<int32_t, int32_t> VisibleScrollingRange();
    void UpdateFrozenEdgeDivider();

    // Headers and rows.
    void RebuildColumnHeaders();
    void UpdateColumnHeaderWidths();
    winrt::FrameworkElement CreateColumnHeaderElement(const winrt::DataGridColumn& column, int32_t columnIndex);
    winrt::FrameworkElement CreateCellElement(const winrt::DataGridColumn& column, int32_t columnIndex, int32_t panelColumn);
    void SyncCells(const winrt::Grid& panel, int32_t first, int32_t last, int32_t panelStart);
    void SyncAllRowElements();
    void ApplyHorizontalOffset(double offset);
    void ApplyHorizontalOffsetToRow(const winrt::Grid& row);
    void MeasureAutoWidthCells(const winrt::UIElement& rowElement);
    void UpdateRowsRepeaterSource();

    // Header gestures: sort (DataGrid_Sorting.cpp) and keyboard resize (DataGridColumnHeader.cpp).
    void OnColumnHeaderClick(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& args);
    void OnColumnHeaderKeyDown(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args);
    bool CanUserSortColumn(const winrt::DataGridColumn& column);
    void RefreshColumnHeaderSortStates();
    void RefreshColumnHeaderSortState(size_t columnIndex);
    bool TryKeyboardResizeColumn(int32_t columnIndex, double delta);

    // Row activation selects the row's item or the pressed cell (DataGrid_Selection.cpp).
    void HookRowSelectionInput(const winrt::Button& rowElement);
    void OnRowClick(const winrt::IInspectable& sender, const winrt::RoutedEventArgs& args);
    void OnRowPointerPressed(const winrt::IInspectable& sender, const winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs& args);
    void OnRowKeyDown(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args);
    void OnRowLostFocus(const winrt::IInspectable& sender);
    void SelectFromRow(const winrt::UIElement& rowElement, int32_t pressedColumnIndex, bool toggle, bool range);
    // The item the repeater realized the row for; the DataContext only for a row the repeater is not showing.
    winrt::IInspectable RowItemOf(const winrt::UIElement& rowElement);
    winrt::DataGridColumn SelectionColumnFor(int32_t pressedColumnIndex);
    bool HandleSelectionKey(const winrt::KeyRoutedEventArgs& args);
    void UpdateRowSelectionVisual(const winrt::UIElement& rowElement);

    // Keyboard and focus (DataGrid_Keyboard.cpp).
    void OnPreviewKeyDownHandler(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args);
    void OnKeyDownAfterDescendants(const winrt::IInspectable& sender, const winrt::KeyRoutedEventArgs& args);
    void OnRowCellsKeyDown(const winrt::KeyRoutedEventArgs& args);
    void OnRootGettingFocus(const winrt::UIElement& sender, const winrt::GettingFocusEventArgs& args);
    void EnsureColumnInView(int32_t columnIndex);
    winrt::UIElement FindCellElement(const winrt::UIElement& rowElement, int32_t columnIndex) const;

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
    winrt::UIElement::PreviewKeyDown_revoker m_previewKeyDownRevoker{};
    // RegisterPropertyChangedCallback(Header, Width, MinWidth, MaxWidth, SortDirection, CanUserSort) per column;
    // rebuilt on Columns changes.
    std::vector<PropertyChanged_revoker> m_columnPropertyRevokers;
    // Per header; rebuilt with the headers.
    std::vector<winrt::ButtonBase::Click_revoker> m_headerClickRevokers;
    std::vector<winrt::UIElement::KeyDown_revoker> m_headerKeyDownRevokers;
    // Per row element; rows are pooled by m_rowFactory, so this grows only with the realized + pooled rows.
    std::vector<winrt::ButtonBase::Click_revoker> m_rowClickRevokers;
    std::vector<winrt::UIElement::LostFocus_revoker> m_rowLostFocusRevokers;

    // Code-built header and row visuals (stock elements until the private primitives exist).
    tracker_ref<winrt::StackPanel> m_frozenHeadersPanel{ this };
    tracker_ref<winrt::StackPanel> m_scrollingHeadersPanel{ this };
    std::vector<winrt::FrameworkElement> m_headerElements;
    tracker_ref<winrt::Style> m_columnHeaderStyle{ this };
    tracker_ref<winrt::Style> m_rowStyle{ this };
    tracker_ref<winrt::Style> m_cellSelectedStyle{ this };
    tracker_ref<winrt::Microsoft::UI::Xaml::IElementFactory> m_rowFactory{ this };
    tracker_ref<winrt::IValueConverter> m_checkGlyphConverter{ this };

    DataGridRowsView m_rowsView{ this };
    DataGridSortController m_sortController{ *this, m_rowsView };
    DataGridSelectionController m_selectionController{ *this, m_rowsView, m_selectedItems, m_selectedCells };
    DataGridKeyboardNavigator m_keyboardNavigator{ *this };
    DataGridColumnLayout m_columnLayout;
    DataGridColumnGenerator m_columnGenerator;
    std::vector<winrt::DataGridColumn> m_generatedColumns;
    std::vector<double> m_autoCellWidths;

    // Rows stamp (columns version, widths version) in their Tag; a mismatch rebuilds or re-sizes them.
    uint32_t m_columnsVersion{ 1 };
    uint32_t m_widthsVersion{ 1 };
    double m_horizontalOffset{ 0.0 };
    double m_lastAvailableWidth{ std::numeric_limits<double>::infinity() };
    std::pair<int32_t, int32_t> m_lastVisibleRange{ 0, -1 };
    bool m_isRowsSourceAttached{ false };

    // The cell under the last press on a row, consumed by that row's Click (SelectionUnit=Cell). A key press on the
    // row clears it so a keyboard activation never uses a stale pointer column.
    winrt::weak_ref<winrt::UIElement> m_pressedRow{ nullptr };
    int32_t m_pressedColumnIndex{ -1 };
    // The row that Space already selected on key down; the Button's key-up Click for that press is consumed, not
    // applied a second time (a second Ctrl+Space toggle would undo the first).
    winrt::weak_ref<winrt::UIElement> m_keySelectedRow{ nullptr };
    // Enter or Escape on a body cell, marked handled only while it passes the row Button stand-in (which would click
    // on Enter) and handed back unhandled at the grid, so the app sees it (B-33).
    winrt::VirtualKey m_shieldedKey{ winrt::VirtualKey::None };
    // The row ItemsRepeater is clearing; it moves focus off that row right after ElementClearing. Reset when the row
    // is prepared again.
    winrt::weak_ref<winrt::UIElement> m_clearingRow{ nullptr };
};
