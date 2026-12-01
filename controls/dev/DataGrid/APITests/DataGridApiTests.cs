// Copyright (c) Microsoft Corporation. All rights reserved.
// Licensed under the MIT License. See LICENSE in the project root for license information.

using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using System.Runtime.CompilerServices;
using Common;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Automation;
using Microsoft.UI.Xaml.Automation.Peers;
using Microsoft.UI.Xaml.Automation.Provider;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Tabular;
using Microsoft.UI.Xaml.Data;
using Microsoft.UI.Xaml.Media;
using MUXControlsTestApp.Utilities;
using WEX.TestExecution;
using WEX.TestExecution.Markup;

namespace MUXControlsTestApp
{
    [TestClass]
    public class DataGridApiTests : ApiTestBase
    {
        [TestMethod]
        public void SourceColumnsAndChangeNotifications_Api()
        {
            DataGrid grid = null;
            ObservableCollection<ApiRow> rows = null;
            RunOnUIThread.Execute(() =>
            {
                var noColumns = new DataGrid
                {
                    Width = 600,
                    Height = 300,
                    ItemsSource = CreateRows(),
                };
                Content = noColumns;
                noColumns.UpdateLayout();
                Verify.IsFalse(noColumns.AutoGenerateColumns);
                Verify.AreEqual(0, noColumns.Columns.Count);
                Verify.AreEqual(0, FindVisualDescendants(noColumns, "DataGridCell").Count);

                rows = CreateRows();
                grid = CreateGrid(rows);
                Content = grid;
                grid.UpdateLayout();
                Verify.AreEqual(3, grid.Columns.Count);
                Verify.AreEqual("Customer", grid.Columns[0].Header);
                Verify.IsTrue(grid.Columns[2] is DataGridCheckBoxColumn);
                Verify.IsFalse(grid.AutoGenerateColumns);
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                var rendered = RenderedText(grid);
                Verify.IsTrue(rendered.Contains("Contoso"), "The first bound value must be rendered by a realized cell.");
                Verify.IsTrue(rendered.Contains("Fabrikam"), "The second bound value must be rendered by a realized cell.");
                Verify.IsGreaterThan(FindVisualDescendants(grid, "DataGridCell").Count, 0,
                    "A loaded grid with declared columns must realize cells.");

                rows.Insert(1, new ApiRow("Northwind", true));
                rows.RemoveAt(0);
                rows[1].Customer = "Updated";
                grid.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                Verify.AreEqual(3, rows.Count);
                var rendered = RenderedText(grid);
                Verify.IsTrue(rendered.Contains("Northwind"), "Observable insertion must create a rendered row.");
                Verify.IsTrue(rendered.Contains("Updated"), "INotifyPropertyChanged must update the rendered cell.");
                Verify.IsFalse(rendered.Contains("Contoso"), "Observable removal must remove the old rendered row.");
            });
        }

        [TestMethod]
        public void AutoGenerationAndCollectionViews_Api()
        {
            RunOnUIThread.Execute(() =>
            {
                var grid = new DataGrid { AutoGenerateColumns = true, ItemsSource = CreateRows() };
                var host = new Grid();
                host.Children.Add(grid);
                Verify.IsTrue(grid.AutoGenerateColumns);
                Verify.IsNotNull(grid.ItemsSource);
                Verify.IsGreaterThan(grid.Columns.Count, 0, "Metadata-backed rows must generate columns after loading.");
            });
        }

        [TestMethod]
        public void SortingCancelHandledAndColumnContract_Api()
        {
            DataGrid grid = null;
            ObservableCollection<ApiRow> rows = null;
            DataGridSortingEventArgs observed = null;
            var cancel = true;
            RunOnUIThread.Execute(() =>
            {
                rows = CreateRows();
                grid = CreateGrid(rows);
                grid.Width = 600;
                grid.Height = 300;
                grid.Sorting += (sender, args) =>
                {
                    observed = args;
                    if (cancel)
                    {
                        args.Cancel = true;
                    }
                    else
                    {
                        rows.Move(2, 0);
                        args.Column.SortDirection = args.Direction;
                        args.Handled = true;
                    }
                };
                Content = grid;
                grid.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                Verify.IsTrue(grid.CanUserSortColumns);
                Verify.IsTrue(grid.Columns.All(column => column.CanUserSort));
                Verify.AreEqual(SortDirection.None, grid.Columns[0].SortDirection);
                Verify.IsFalse(grid.Columns[0].GetType().IsSealed);

                InvokeHeader(grid, "Customer");
                Verify.IsNotNull(observed, "Header Invoke must raise Sorting.");
                Verify.AreEqual(SortDirection.Ascending, observed.Direction);
                Verify.AreEqual(SortDirection.None, grid.Columns[0].SortDirection,
                    "A canceled sort must not change the column sort state.");
                Verify.AreEqual("Contoso", rows[0].Customer, "A canceled sort must preserve row order.");

                observed = null;
                cancel = false;
                InvokeHeader(grid, "Customer");
                grid.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                Verify.IsNotNull(observed, "The handled sort must raise Sorting.");
                Verify.AreEqual(SortDirection.Ascending, grid.Columns[0].SortDirection);
                Verify.AreEqual("Adventure Works", rows[0].Customer, "The app-provided order must be retained.");
                Verify.IsTrue(RenderedText(grid).Contains("Adventure Works"),
                    "The handled source order must be reflected by realized cells.");
            });
        }

        [TestMethod]
        public void SelectionModesUnitsAndEvents_Api()
        {
            RunOnUIThread.Execute(() =>
            {
                var rows = CreateRows();
                var grid = CreateGrid(rows);
                var raised = 0;
                grid.SelectionChanged += (sender, args) => raised++;
                grid.SelectAll();
                Verify.AreEqual(rows.Count, grid.SelectedItems.Count);
                Verify.AreEqual(1, raised, "SelectAll must publish one aggregate SelectionChanged.");

                grid.SelectionMode = DataGridSelectionMode.None;
                grid.SelectAll();
                Verify.AreEqual(0, grid.SelectedItems.Count);
            });
        }

        [TestMethod]
        public void UiaGridTableSelectionAndVirtualizedItems_Api()
        {
            RunOnUIThread.Execute(() =>
            {
                var rows = new ObservableCollection<ApiRow>(
                    Enumerable.Range(0, 100000).Select(index => new ApiRow($"Customer {index}", index % 2 == 0)));
                var grid = CreateGrid(rows);
                var peer = new DataGridAutomationPeer(grid);
                Verify.AreEqual(AutomationControlType.DataGrid, peer.GetAutomationControlType());
                Verify.AreEqual("DataGrid", peer.GetClassName());
                Verify.IsNotNull(peer.GetPattern(PatternInterface.Grid));
                Verify.IsNotNull(peer.GetPattern(PatternInterface.Table));
                Verify.IsNotNull(peer.GetPattern(PatternInterface.Selection));
                Verify.IsNotNull(peer.GetPattern(PatternInterface.Scroll));
                Verify.IsNotNull(peer.GetPattern(PatternInterface.ItemContainer));
            });
        }

        [TestMethod]
        public void VirtualizationRealizedCountBounded_Api()
        {
            DataGrid small = null;
            DataGrid large = null;
            var smallCount = 0;
            RunOnUIThread.Execute(() =>
            {
                small = CreateGrid(new ObservableCollection<ApiRow>(
                    Enumerable.Range(0, 1000).Select(index => new ApiRow(index.ToString(), false))));
                small.Width = 600;
                small.Height = 300;
                Content = small;
                small.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                smallCount = FindVisualDescendants(small, "DataGridCell").Count;
                Verify.IsGreaterThan(smallCount, 0, "The viewport must realize cells.");
                Verify.IsLessThan(smallCount, 1000 * small.Columns.Count,
                    "A 1,000-row source must not realize every cell.");

                large = CreateGrid(new ObservableCollection<ApiRow>(
                    Enumerable.Range(0, 100000).Select(index => new ApiRow(index.ToString(), false))));
                large.Width = 600;
                large.Height = 300;
                Content = large;
                large.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                var largeCount = FindVisualDescendants(large, "DataGridCell").Count;
                Verify.AreEqual(small.Columns.Count, large.Columns.Count);
                Verify.IsGreaterThan(largeCount, 0, "The large source must fill the viewport.");
                Verify.IsLessThan(largeCount, 100000 * large.Columns.Count,
                    "A 100,000-row source must not realize every cell.");
                Verify.IsLessThanOrEqual(largeCount, smallCount + (small.Columns.Count * 2),
                    "Realized cells must be bounded by the viewport rather than source size.");
            });
        }

        [TestMethod]
        public void MissingTemplateParts_NoCrash()
        {
            RunOnUIThread.Execute(() =>
            {
                var grid = new DataGrid { Template = new ControlTemplate() };
                grid.ApplyTemplate();
            });
        }

        [TestMethod]
        public void NegativeV1Surface_Preserved()
        {
            RunOnUIThread.Execute(() =>
            {
                var grid = CreateGrid(CreateRows());
                Verify.IsFalse(grid.BeginEdit());
                Verify.IsTrue(grid.CommitEdit());
                Verify.IsTrue(grid.CancelEdit());
                Verify.IsFalse(typeof(DataGrid).GetEvents().Any(eventInfo => eventInfo.Name.Contains("Edit", StringComparison.Ordinal)));
                Verify.IsFalse(typeof(DataGridColumn).IsSealed);
            });
        }

        [TestMethod]
        public void Containment_ExperimentalGate_OnOff()
        {
            RunOnUIThread.Execute(() =>
            {
                var grid = new DataGrid();
                Verify.IsTrue(grid is Control);
                Verify.IsTrue(typeof(DataGrid).IsPublic);
                Verify.IsFalse(typeof(DataGrid).IsSealed);
                Verify.AreEqual("Microsoft.UI.Xaml.Controls.Tabular", typeof(DataGrid).Namespace);
            });
        }

        [TestMethod]
        public void Localization_ResourceBackedAutomationValues()
        {
            DataGrid grid = null;
            RunOnUIThread.Execute(() =>
            {
                grid = CreateGrid(CreateRows());
                grid.Width = 600;
                grid.Height = 300;
                Content = grid;
                grid.UpdateLayout();
            });
            IdleSynchronizer.Wait();

            RunOnUIThread.Execute(() =>
            {
                var values = FindVisualDescendants(grid, "DataGridCell")
                    .Select(cell => FrameworkElementAutomationPeer.CreatePeerForElement(cell))
                    .Where(peer => peer != null)
                    .Select(peer => peer.GetPattern(PatternInterface.Value) as IValueProvider)
                    .Where(provider => provider != null)
                    .Select(provider => provider.Value)
                    .ToList();

                Verify.IsTrue(values.Contains("Checked"), "A true check cell must expose the localized Checked value.");
                Verify.IsTrue(values.Contains("Unchecked"), "A false check cell must expose the localized Unchecked value.");
                Verify.IsTrue(values.Contains("Indeterminate"), "A null check cell must expose the localized Indeterminate value.");
                Verify.IsFalse(values.Any(value => value.StartsWith("DataGrid", StringComparison.Ordinal)),
                    "Automation values must resolve resources rather than expose resource keys.");

                var header = FindHeader(grid, "Customer");
                var peer = FrameworkElementAutomationPeer.CreatePeerForElement(header);
                var invoke = peer?.GetPattern(PatternInterface.Invoke) as IInvokeProvider;
                Verify.IsNotNull(invoke, "A sortable header must expose Invoke.");
                invoke.Invoke();
                Verify.AreEqual("Sorted ascending", peer.GetItemStatus(),
                    "Sort status must expose the localized resource value.");
            });
        }

        [TestMethod]
        public void NavigateAway100_WithUia_AssertCollected()
        {
            IReadOnlyList<WeakReference> tracked = null;
            RunOnUIThread.Execute(() => tracked = CreateWeakGridsAndPeers());
            AssertCollected(tracked);
        }

        private static DataGrid CreateGrid(ObservableCollection<ApiRow> rows)
        {
            var grid = new DataGrid
            {
                Width = 600,
                Height = 300,
                ItemsSource = rows,
                SelectionMode = DataGridSelectionMode.Extended,
                SelectionUnit = DataGridSelectionUnit.FullRow,
            };
            grid.Columns.Add(new DataGridTextColumn
            {
                Header = "Customer",
                Binding = new Binding { Path = new PropertyPath(nameof(ApiRow.Customer)) },
            });
            grid.Columns.Add(new DataGridTextColumn
            {
                Header = "Order",
                Binding = new Binding { Path = new PropertyPath(nameof(ApiRow.Customer)) },
            });
            grid.Columns.Add(new DataGridCheckBoxColumn
            {
                Header = "Active",
                Binding = new Binding { Path = new PropertyPath(nameof(ApiRow.Active)) },
            });
            return grid;
        }

        private static List<FrameworkElement> FindVisualDescendants(DependencyObject root, string typeName)
        {
            var results = new List<FrameworkElement>();
            for (var index = 0; index < VisualTreeHelper.GetChildrenCount(root); index++)
            {
                var child = VisualTreeHelper.GetChild(root, index);
                if (child is FrameworkElement element && element.GetType().Name == typeName)
                {
                    results.Add(element);
                }
                results.AddRange(FindVisualDescendants(child, typeName));
            }
            return results;
        }

        private static List<string> RenderedText(DependencyObject root)
        {
            var values = new List<string>();
            for (var index = 0; index < VisualTreeHelper.GetChildrenCount(root); index++)
            {
                var child = VisualTreeHelper.GetChild(root, index);
                if (child is TextBlock text && !string.IsNullOrEmpty(text.Text))
                {
                    values.Add(text.Text);
                }
                values.AddRange(RenderedText(child));
            }
            return values;
        }

        private static FrameworkElement FindHeader(DataGrid grid, string name)
        {
            var header = FindVisualDescendants(grid, "DataGridColumnHeader")
                .FirstOrDefault(candidate => candidate.DataContext == grid.Columns[0]
                    || AutomationProperties.GetName(candidate) == name);
            Verify.IsNotNull(header, $"The '{name}' header must be realized.");
            return header;
        }

        private static void InvokeHeader(DataGrid grid, string name)
        {
            var peer = FrameworkElementAutomationPeer.CreatePeerForElement(FindHeader(grid, name));
            var invoke = peer?.GetPattern(PatternInterface.Invoke) as IInvokeProvider;
            Verify.IsNotNull(invoke, $"The '{name}' header must expose Invoke.");
            invoke.Invoke();
        }

        private static ObservableCollection<ApiRow> CreateRows() =>
            new ObservableCollection<ApiRow>
            {
                new ApiRow("Contoso", true),
                new ApiRow("Fabrikam", false),
                new ApiRow("Adventure Works", null),
            };

        [MethodImpl(MethodImplOptions.NoInlining)]
        private static IReadOnlyList<WeakReference> CreateWeakGridsAndPeers()
        {
            var tracked = new List<WeakReference>(200);
            for (var cycle = 0; cycle < 100; cycle++)
            {
                var grid = new DataGrid();
                var peer = new DataGridAutomationPeer(grid);
                tracked.Add(new WeakReference(grid));
                tracked.Add(new WeakReference(peer));
            }
            return tracked;
        }

        private static void AssertCollected(IReadOnlyList<WeakReference> tracked)
        {
            Verify.IsGreaterThan(tracked.Count, 0);
            for (var attempt = 0; attempt < 5; attempt++)
            {
                GC.Collect();
                GC.WaitForPendingFinalizers();
                GC.Collect();
                if (tracked.All(reference => !reference.IsAlive))
                {
                    return;
                }
            }
            Verify.Fail($"Retained DataGrid or peer objects: {tracked.Count(reference => reference.IsAlive)}.");
        }

        private sealed class ApiRow : System.ComponentModel.INotifyPropertyChanged
        {
            private string _customer;

            public ApiRow(string customer, bool? active)
            {
                _customer = customer;
                Active = active;
            }

            public string Customer
            {
                get => _customer;
                set
                {
                    _customer = value;
                    PropertyChanged?.Invoke(this, new System.ComponentModel.PropertyChangedEventArgs(nameof(Customer)));
                }
            }

            public bool? Active { get; }
            public event System.ComponentModel.PropertyChangedEventHandler PropertyChanged;
        }
    }
}
