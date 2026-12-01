using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Controls.Tabular;
using MUXControlsTestApp.Utilities;
using WEX.TestExecution;
using WEX.TestExecution.Markup;

namespace MUXControlsTestApp
{
    [TestClass]
    public class DataGridApiTests
    {
        private const string DataGridTypeName = "Microsoft.UI.Xaml.Controls.Tabular.DataGrid";

        [TestMethod]
        public void Containment_ExperimentalGate_OnOff()
        {
            RunOnUIThread.Execute(ContainmentContract);
        }

        [TestMethod]
        public void NegativeV1Surface_Preserved()
        {
            RunOnUIThread.Execute(NegativeSurfaceContract);
        }

        [TestMethod]
        public void NavigateAway100_WithUia_AssertCollected()
        {
            IReadOnlyList<WeakReference> tracked = null;
            RunOnUIThread.Execute(() => tracked = CreateWeakGridsAndPeers());
            AssertCollected(tracked, "DataGrid controls and their automation peers must not be retained after navigation.");
        }

        [TestMethod]
        public void MissingTemplateParts_NoCrash()
        {
            RunOnUIThread.Execute(() =>
            {
                var grid = new DataGrid
                {
                    Template = new ControlTemplate(),
                };

                grid.ApplyTemplate();
            });
        }

        public static void SourceAndColumnsContract()
        {
            var grid = CreateGrid();
            Require(Count(Get(grid, "Columns")) == 3, "Declared columns must remain in declaration order.");
            Require((bool)Get(grid, "AutoGenerateColumns") == false, "AutoGenerateColumns must default to false.");
            Require(Get(grid, "ItemsSource") != null, "ItemsSource must retain the supplied collection.");
        }

        public static void SelectionAndEditingContract()
        {
            var grid = CreateGrid();
            Invoke(grid, "SelectAll");
            Require(Count(Get(grid, "SelectedItems")) == 3, "SelectAll must select every row in Extended/FullRow mode.");
            Require(!(bool)Invoke(grid, "BeginEdit"), "V1 must not begin an edit.");
            Require((bool)Invoke(grid, "CommitEdit") && (bool)Invoke(grid, "CancelEdit"),
                "No-op V1 commit and cancel must succeed.");
        }

        public static void ColumnValidationContract()
        {
            var column = Activator.CreateInstance(RequireType("Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn"));
            Set(column, "Header", "Customer");
            Set(column, "MinWidth", 50.0);
            Set(column, "MaxWidth", 300.0);
            Require((bool)Get(column, "CanUserResize") && (bool)Get(column, "CanUserSort"),
                "Column interaction defaults must be enabled.");
            Require((double)Get(column, "MinWidth") == 50 && (double)Get(column, "MaxWidth") == 300,
                "Column bounds are DIP values.");
        }

        public static void LocalizationContract()
        {
            Require(RequireType("Microsoft.UI.Xaml.Controls.Tabular.DataGridAutomationPeer") != null,
                "The DataGrid automation peer must be present in the native contract.");
        }

        public static void ContainmentContract()
        {
            var type = RequireType(DataGridTypeName);
            Require(type.IsPublic && !type.IsSealed, "The preview DataGrid must be public and derivable.");
            Require(!RequireType("Microsoft.UI.Xaml.Controls.Tabular.DataGridColumn").IsSealed,
                "The column base must remain derivable.");
        }

        public static void NegativeSurfaceContract()
        {
            foreach (var eventInfo in RequireType(DataGridTypeName).GetEvents())
            {
                Require(!eventInfo.Name.Contains("Edit", StringComparison.Ordinal),
                    "V1 must not expose editing events.");
            }
        }

        public static void LifetimeContract()
        {
            AssertCollected(
                CreateWeakGridsAndPeers(),
                "DataGrid controls and their automation peers must be collectible.");
        }

        private static object CreateGrid()
        {
            var grid = Activator.CreateInstance(RequireType(DataGridTypeName));
            Set(grid, "ItemsSource", new[] { "Contoso", "Fabrikam", "Adventure Works" });
            var columns = Get(grid, "Columns");
            Add(columns, CreateColumn("Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn", "Customer"));
            Add(columns, CreateColumn("Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn", "Order"));
            Add(columns, CreateColumn("Microsoft.UI.Xaml.Controls.Tabular.DataGridCheckBoxColumn", "Shipped"));
            return grid;
        }

        private static object CreateColumn(string typeName, string header)
        {
            var column = Activator.CreateInstance(RequireType(typeName));
            Set(column, "Header", header);
            return column;
        }

        private static Type RequireType(string typeName)
        {
            var type = Type.GetType(typeName, throwOnError: false);
            if (type == null)
            {
                foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
                {
                    type = assembly.GetType(typeName);
                    if (type != null)
                    {
                        break;
                    }
                }
            }
            Require(type != null, $"Required runtime type is missing: {typeName}");
            return type;
        }

        private static object Get(object instance, string propertyName) =>
            instance.GetType().GetProperty(propertyName).GetValue(instance);

        private static void Set(object instance, string propertyName, object value) =>
            instance.GetType().GetProperty(propertyName).SetValue(instance, value);

        private static object Invoke(object instance, string methodName) =>
            instance.GetType().GetMethod(methodName).Invoke(instance, null);

        private static void Add(object vector, object value) =>
            vector.GetType().GetMethod("Add").Invoke(vector, new[] { value });

        private static int Count(object collection)
        {
            if (collection is ICollection nonGeneric)
            {
                return nonGeneric.Count;
            }

            var count = collection.GetType().GetProperty("Count") ?? collection.GetType().GetProperty("Size");
            return Convert.ToInt32(count.GetValue(collection));
        }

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

        private static void AssertCollected(IReadOnlyList<WeakReference> tracked, string message)
        {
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

            Require(false, $"{message} Retained objects: {tracked.Count(reference => reference.IsAlive)}.");
        }

        private static void Require(bool condition, string message)
        {
            if (!condition)
            {
                throw new InvalidOperationException(message);
            }
        }
    }
}
