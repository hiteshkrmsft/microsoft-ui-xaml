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
}

winrt::ItemsSourceView DataGridRowsView::View() const
{
    return m_view.get();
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
