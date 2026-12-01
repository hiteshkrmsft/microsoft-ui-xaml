// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#pragma once

#include "pch.h"
#include "common.h"

// Display-order projection of DataGrid.ItemsSource. Wraps the app source in one ItemsSourceView and counts source
// generations so queued work can detect a swap. Unsorted, PART_RowsRepeater consumes the source view directly;
// sorted, it consumes a second view over the sort permutation, which changes with one Reset per sort.
class DataGridRowsView
{
public:
    explicit DataGridRowsView(const ITrackerHandleManager* owner);

    void SetSource(winrt::IInspectable const& source);
    void BumpGeneration() noexcept { ++m_generation; }

    // Rows in display order: the permutation when one is set, else the source.
    winrt::ItemsSourceView View() const;
    // Rows in source order; Size and GetAt read this view.
    winrt::ItemsSourceView SourceView() const;
    int32_t Size() const;
    winrt::IInspectable GetAt(int32_t index) const;
    uint32_t Generation() const noexcept { return m_generation; }

    void SetPermutation(std::vector<winrt::IInspectable> const& items);
    void ClearPermutation();
    bool IsPermuted() const noexcept { return m_isPermuted; }

private:
    tracker_ref<winrt::ItemsSourceView> m_view;
    tracker_ref<winrt::IObservableVector<winrt::IInspectable>> m_permutedItems;
    tracker_ref<winrt::ItemsSourceView> m_permutedView;
    uint32_t m_generation{ 0 };
    bool m_isPermuted{ false };
};

// Element factory for PART_RowsRepeater. Rows are stock XAML elements until the private DataGridRow /
// DataGridCell runtimeclasses exist; the owning DataGrid builds and re-syncs them.
class DataGridRowFactory :
    public winrt::implements<DataGridRowFactory, winrt::Microsoft::UI::Xaml::IElementFactory>
{
public:
    explicit DataGridRowFactory(winrt::DataGrid const& owner);

    winrt::UIElement GetElement(winrt::Microsoft::UI::Xaml::ElementFactoryGetArgs const& args);
    void RecycleElement(winrt::Microsoft::UI::Xaml::ElementFactoryRecycleArgs const& args);

private:
    winrt::weak_ref<winrt::DataGrid> m_owner;
    winrt::RecyclePool m_recyclePool;
};

// Maps a check box column's bound value to a glyph: true -> checked, false -> unchecked, null or
// non-Boolean -> indeterminate. The glyph shape (not color) carries the state.
class DataGridCheckGlyphConverter :
    public winrt::implements<DataGridCheckGlyphConverter, winrt::IValueConverter>
{
public:
    static winrt::hstring GlyphFor(winrt::IInspectable const& value);

    winrt::IInspectable Convert(
        winrt::IInspectable const& value,
        winrt::TypeName const& targetType,
        winrt::IInspectable const& parameter,
        winrt::hstring const& language);

    winrt::IInspectable ConvertBack(
        winrt::IInspectable const& value,
        winrt::TypeName const& targetType,
        winrt::IInspectable const& parameter,
        winrt::hstring const& language);
};
