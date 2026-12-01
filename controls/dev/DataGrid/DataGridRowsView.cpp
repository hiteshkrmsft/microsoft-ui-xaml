// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

#include "pch.h"
#include "common.h"
#include "DataGrid.h"
#include "DataGridRowsView.h"

namespace
{
    constexpr std::wstring_view c_checkedGlyph{ L"\uE73A" };
    constexpr std::wstring_view c_uncheckedGlyph{ L"\uE739" };
    constexpr std::wstring_view c_indeterminateGlyph{ L"\uE73C" };
}

DataGridRowsView::DataGridRowsView(const ITrackerHandleManager* owner)
    : m_view(owner)
    , m_permutedItems(owner)
    , m_permutedView(owner)
{
}

void DataGridRowsView::SetSource(winrt::IInspectable const& source)
{
    winrt::ItemsSourceView view{ nullptr };
    if (source)
    {
        view = source.try_as<winrt::ItemsSourceView>();
        if (!view)
        {
            view = winrt::ItemsSourceView(source);
        }
    }

    m_view.set(view);
    ++m_generation;

    // The permutation belongs to the old rows; the sort controller re-applies its keys to the new ones.
    ClearPermutation();
}

winrt::ItemsSourceView DataGridRowsView::View() const
{
    return m_isPermuted ? m_permutedView.get() : m_view.get();
}

winrt::ItemsSourceView DataGridRowsView::SourceView() const
{
    return m_view.get();
}

void DataGridRowsView::SetPermutation(std::vector<winrt::IInspectable> const& items)
{
    auto permutedItems = m_permutedItems.get();
    if (!permutedItems)
    {
        permutedItems = winrt::single_threaded_observable_vector<winrt::IInspectable>();
        m_permutedItems.set(permutedItems);
        m_permutedView.set(winrt::ItemsSourceView(permutedItems));
    }

    // ReplaceAll raises a single Reset, so the repeater re-realizes once per sort.
    permutedItems.ReplaceAll(items);
    m_isPermuted = true;
}

void DataGridRowsView::ClearPermutation()
{
    m_isPermuted = false;

    // Never keep the app's items alive through a permutation nobody shows.
    if (auto const permutedItems = m_permutedItems.get(); permutedItems && permutedItems.Size() > 0)
    {
        permutedItems.Clear();
    }
}

int32_t DataGridRowsView::Size() const
{
    auto const view = m_view.get();
    return view ? view.Count() : 0;
}

winrt::IInspectable DataGridRowsView::GetAt(int32_t index) const
{
    auto const view = m_view.get();
    return view && index >= 0 && index < view.Count() ? view.GetAt(index) : nullptr;
}

DataGridRowFactory::DataGridRowFactory(winrt::DataGrid const& owner)
    : m_owner(owner)
{
}

winrt::UIElement DataGridRowFactory::GetElement(winrt::Microsoft::UI::Xaml::ElementFactoryGetArgs const& args)
{
    auto const owner = m_owner.get();
    if (!owner)
    {
        return winrt::Grid{};
    }

    auto const ownerImpl = winrt::get_self<DataGrid>(owner);
    auto element = m_recyclePool.TryGetElement(L"" /* key */, args.Parent());
    if (!element)
    {
        element = ownerImpl->CreateRowElement();
    }

    ownerImpl->SyncRowElement(element);
    return element;
}

void DataGridRowFactory::RecycleElement(winrt::Microsoft::UI::Xaml::ElementFactoryRecycleArgs const& args)
{
    m_recyclePool.PutElement(args.Element(), L"" /* key */, args.Parent());
}

winrt::hstring DataGridCheckGlyphConverter::GlyphFor(winrt::IInspectable const& value)
{
    if (value)
    {
        if (auto const boolean = value.try_as<winrt::IReference<bool>>())
        {
            return winrt::hstring{ boolean.Value() ? c_checkedGlyph : c_uncheckedGlyph };
        }
    }

    return winrt::hstring{ c_indeterminateGlyph };
}

winrt::IInspectable DataGridCheckGlyphConverter::Convert(
    winrt::IInspectable const& value,
    winrt::TypeName const& /*targetType*/,
    winrt::IInspectable const& /*parameter*/,
    winrt::hstring const& /*language*/)
{
    return winrt::box_value(GlyphFor(value));
}

winrt::IInspectable DataGridCheckGlyphConverter::ConvertBack(
    winrt::IInspectable const& /*value*/,
    winrt::TypeName const& /*targetType*/,
    winrt::IInspectable const& /*parameter*/,
    winrt::hstring const& /*language*/)
{
    // V1 cells are read-only; the glyph binding is OneWay.
    throw winrt::hresult_not_implemented();
}
