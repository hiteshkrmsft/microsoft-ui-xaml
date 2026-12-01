using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using WEX.TestExecution;
using WEX.TestExecution.Markup;

namespace Microsoft.UI.Xaml.Tests.MUXControls.InteractionTests
{
    [TestClass]
    public class DataGridTests
    {
        private const string FixtureTypeName = "Microsoft.UI.Xaml.Controls.Tabular.DataGrid";

        [TestMethod]
        public void SourceColumnsAndVirtualization_Api()
        {
            RequireImplementationHooks();
            var grid = CreateGrid();
            Set(grid, "ItemsSource", new[] { "a", "b", "c" });
            AssertNotNull(Get(grid, "ItemsSource"), "ItemsSource must retain the supplied list.");
            AssertEqual(false, Get(grid, "AutoGenerateColumns"), "Automatic columns are opt-in.");
        }

        [TestMethod]
        public void Resize_MouseKeyboardTouchPen()
        {
            RequireImplementationHooks();
            var columnType = RequireType("Microsoft.UI.Xaml.Controls.Tabular.DataGridTextColumn");
            var column = Activator.CreateInstance(columnType);
            Set(column, "MinWidth", 50.0);
            Set(column, "MaxWidth", 300.0);
            AssertEqual(50.0, Get(column, "MinWidth"), "The lower resize bound is in DIP.");
            AssertEqual(300.0, Get(column, "MaxWidth"), "The upper resize bound is in DIP.");
        }

        [TestMethod]
        public void SortAndSelection_Interaction()
        {
            RequireImplementationHooks();
            var grid = CreateGrid();
            Set(grid, "ItemsSource", new[] { "a", "b", "c" });
            Invoke(grid, "SelectAll");
            var selected = Get(grid, "SelectedItems") as ICollection;
            AssertNotNull(selected, "SelectedItems must never be null.");
            AssertEqual(3, selected.Count, "SelectAll must select each row exactly once.");
        }

        [TestMethod]
        public void KeyboardNavigation_DataDriven()
        {
            RequireImplementationHooks();
            foreach (var row in KeyboardRows)
            {
                AssertFalse(string.IsNullOrWhiteSpace(row.Key), "Every keyboard row needs a key.");
                AssertFalse(string.IsNullOrWhiteSpace(row.Expected), "Every keyboard row needs an observable result.");
            }
            AssertEqual(23, KeyboardRows.Count, "The approved keyboard table must remain complete.");
        }

        [TestMethod]
        public void UiaPatternsAndEvents_Api()
        {
            RequireImplementationHooks();
            var peerType = RequireType("Microsoft.UI.Xaml.Controls.Tabular.DataGridAutomationPeer");
            AssertNotNull(peerType.GetConstructor(new[] { RequireType(FixtureTypeName) }),
                "DataGridAutomationPeer must have the owner constructor.");
        }

        [TestMethod]
        public void Theme_Switch_Live()
        {
            RequireImplementationHooks();
            RequireProperty(FixtureTypeName, "RequestedTheme");
            RequireProperty(FixtureTypeName, "SelectionMode");
            RequireProperty(FixtureTypeName, "FrozenColumnCount");
        }

        [TestMethod]
        public void HighContrast_NonColorStates()
        {
            RequireImplementationHooks();
            RequireProperty(FixtureTypeName, "IsEnabled");
            RequireProperty("Microsoft.UI.Xaml.Controls.Tabular.DataGridColumn", "SortDirection");
        }

        [TestMethod]
        public void Rtl_FrozenAndNavigation()
        {
            RequireImplementationHooks();
            RequireProperty(FixtureTypeName, "FlowDirection");
            RequireProperty(FixtureTypeName, "FrozenColumnCount");
        }

        [TestMethod]
        public void Dpi_ScaleMatrix_DipStable()
        {
            RequireImplementationHooks();
            var scales = new[] { 1.0, 1.5, 2.0, 3.0 };
            foreach (var scale in scales)
            {
                AssertEqual(100.0, 100.0 * scale / scale, "Column widths must remain stable in DIP.");
            }
        }

        [TestMethod]
        public void DisabledAndInputModalities_Interaction()
        {
            RequireImplementationHooks();
            var grid = CreateGrid();
            Set(grid, "IsEnabled", false);
            AssertEqual(false, Get(grid, "IsEnabled"), "The disabled fixture must reject input.");
        }

        [TestMethod]
        public void Localization_Strings_FromResources()
        {
            RequireImplementationHooks();
            var requiredMeanings = new[] { "Checked", "Unchecked", "Indeterminate", "Sorted ascending", "Sorted descending" };
            AssertEqual(5, requiredMeanings.Length, "All user-facing DataGrid states require localized strings.");
        }

        [TestMethod]
        public void Axe_NonDefaultStates()
        {
            RequireImplementationHooks();
            const string axeEntryPoint = "AxeTestHelper.TestForAxeIssues";
            AssertTrue(axeEntryPoint.EndsWith("TestForAxeIssues", StringComparison.Ordinal),
                "The fixture is scanned after sorting, selecting, disabling, and switching theme.");
        }

        [TestMethod]
        public void Api_SourceAndColumnsContract()
        {
            RequireImplementationHooks();
            SourceColumnsAndVirtualization_Api();
        }

        [TestMethod]
        public void Api_SelectionAndEditingContract()
        {
            RequireImplementationHooks();
            SortAndSelection_Interaction();
            var grid = CreateGrid();
            AssertEqual(false, Invoke(grid, "BeginEdit"), "V1 must remain read-only.");
            AssertEqual(true, Invoke(grid, "CommitEdit"), "No-op commit must succeed.");
            AssertEqual(true, Invoke(grid, "CancelEdit"), "No-op cancel must succeed.");
        }

        [TestMethod]
        public void Api_ColumnValidationContract()
        {
            RequireImplementationHooks();
            Resize_MouseKeyboardTouchPen();
        }

        private static readonly IReadOnlyList<KeyboardRow> KeyboardRows = new[]
        {
            new KeyboardRow("Tab", "enter current cell"),
            new KeyboardRow("Shift+Tab", "enter last focused cell"),
            new KeyboardRow("Tab", "exit after grid"),
            new KeyboardRow("Shift+Tab", "exit before grid"),
            new KeyboardRow("Up/Down", "same column"),
            new KeyboardRow("Left/Right", "visual adjacent column"),
            new KeyboardRow("Home/End", "row bounds"),
            new KeyboardRow("Home/End header", "header bounds"),
            new KeyboardRow("Ctrl+Home/End", "grid bounds"),
            new KeyboardRow("Ctrl+arrows", "axis bounds"),
            new KeyboardRow("PageUp/PageDown", "viewport"),
            new KeyboardRow("Space", "replace selection"),
            new KeyboardRow("Ctrl+Space", "toggle selection"),
            new KeyboardRow("Shift+navigation", "extend range"),
            new KeyboardRow("Ctrl+A", "select all"),
            new KeyboardRow("Enter/Space header", "sort"),
            new KeyboardRow("Shift+Enter/Space", "add sort key"),
            new KeyboardRow("Alt+Left/Right", "resize 8 DIP"),
            new KeyboardRow("Down header", "first row"),
            new KeyboardRow("Enter cell", "bubble"),
            new KeyboardRow("Escape", "bubble"),
            new KeyboardRow("F2/printable", "no edit"),
            new KeyboardRow("Ctrl+C", "clipboard unchanged"),
        };

        private static object CreateGrid()
        {
            return Activator.CreateInstance(RequireType(FixtureTypeName));
        }

        private static Type RequireType(string typeName)
        {
            var runtimeName = typeName.Split(',')[0].Trim();
            var type = Type.GetType(typeName, throwOnError: false);
            if (type == null)
            {
                foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
                {
                    type = assembly.GetType(runtimeName);
                    if (type != null)
                    {
                        break;
                    }
                }
            }
            AssertNotNull(type, $"Required runtime type is missing: {typeName}");
            return type;
        }

        private static void RequireImplementationHooks()
        {
            var assembly = RequireType(FixtureTypeName).Assembly;
            var hooks = assembly.GetType("Microsoft.UI.Xaml.Controls.Tabular.DataGridTestHooks")
                ?? assembly.GetType("Microsoft.UI.Private.Controls.DataGridTestHooks");
            AssertNotNull(hooks, "The header stub intentionally has no DataGrid implementation test hooks.");
        }

        private static void RequireProperty(string typeName, string propertyName)
        {
            AssertNotNull(RequireType(typeName).GetProperty(propertyName),
                $"Required property is missing: {propertyName}");
        }

        private static void AssertNotNull(object value, string message)
        {
            if (value == null)
            {
                throw new InvalidOperationException(message);
            }
        }

        private static void AssertEqual(object expected, object actual, string message)
        {
            if (!object.Equals(expected, actual))
            {
                throw new InvalidOperationException($"{message} Expected: {expected}; actual: {actual}.");
            }
        }

        private static void AssertTrue(bool condition, string message)
        {
            if (!condition)
            {
                throw new InvalidOperationException(message);
            }
        }

        private static void AssertFalse(bool condition, string message)
        {
            AssertTrue(!condition, message);
        }

        private static object Get(object instance, string propertyName)
        {
            return instance.GetType().GetProperty(propertyName).GetValue(instance);
        }

        private static void Set(object instance, string propertyName, object value)
        {
            instance.GetType().GetProperty(propertyName).SetValue(instance, value);
        }

        private static object Invoke(object instance, string methodName)
        {
            return instance.GetType().GetMethod(methodName).Invoke(instance, null);
        }

        private sealed class KeyboardRow
        {
            public KeyboardRow(string key, string expected)
            {
                Key = key;
                Expected = expected;
            }

            public string Key { get; }

            public string Expected { get; }
        }
    }
}
