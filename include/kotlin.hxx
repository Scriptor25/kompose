#pragma once

#include <hash.hxx>
#include <process.hxx>

#include <toolkit/result.hxx>

#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace kompose
{
    enum class KotlinKLibIrInliner
    {
        None,
        Disabled,
        Full,
    };

    enum class KotlinNameBasedDestructuring
    {
        None,
        OnlySyntax,
        NameMismatch,
        Complete,
    };

    enum class KotlinReturnValueChecker
    {
        None,
        Disable,
        Check,
        Full,
    };

    enum class KotlinWarningLevel
    {
        Error,
        Warning,
        Disabled,
    };

    enum class KotlinJvmDefault
    {
        None,
        Enable,
        NoCompatibility,
        Disable,
    };

    enum class KotlinJvmNullabilityAnnotationReportLevel
    {
        Ignore,
        Warn,
        Strict,
    };

    struct KotlinCommand
    {
        Process Build() const;

        void PushExtra(std::span<const std::string> extra);

        std::vector<std::string> Executable;

        std::unordered_set<std::string> Input;

        std::vector<std::string> Extra;

#pragma region Common

        /** -api-version <version> */
        std::optional<std::string> ApiVersion;
        /** -kotlin-home <path> */
        std::optional<std::string> KotlinHome;
        /** -language-version <version> */
        std::optional<std::string> LanguageVersion;
        /** -opt-in <annotation> */
        std::unordered_set<std::string> OptIn;
        /** -P <plugin>:<pluginId>:<optionName>=<value> */
        std::unordered_map<std::string, std::string> PluginOptions;
        /** -progressive */
        bool Progressive{};
        /** -script */
        bool Script{};
        /** -verbose */
        bool Verbose{};
        /** -Xallow-contracts-on-more-functions */
        bool AllowContractsOnMoreFunctions{};
        /** -Xallow-condition-implies-returns-contracts */
        bool AllowConditionImpliesReturnsContracts{};
        /** -Xallow-holdsin-contract */
        bool AllowHoldsinContract{};
        /** -Xallow-returns-result-of */
        bool AllowReturnsResultOf{};
        /** -Xallow-reified-type-in-catch */
        bool AllowReifiedTypeInCatch{};
        /** -Xcollection-literals */
        bool CollectionLiterals{};
        /** -Xcompiler-plugin-order <plugin before>><plugin after> */
        std::unordered_map<std::string, std::string> CompilerPluginOrder;
        /** -Xdata-flow-based-exhaustiveness */
        bool DataFlowBasedExhaustiveness{};
        /** -Xexplicit-context-arguments */
        bool ExplicitContextArguments{};
        /** -Xklib-ir-inliner (disabled|full) */
        KotlinKLibIrInliner KLibIrInliner{};
        /** -Xintrinsic-const-evaluation */
        bool IntrinsicConstEvaluation{};
        /** -Xname-based-destructuring (only-syntax|name-mismatch|complete) */
        KotlinNameBasedDestructuring NameBasedDestructuring{};
        /** -Xreturn-value-checker (disable|check|full) */
        KotlinReturnValueChecker ReturnValueChecker{};
        /** -nowarn */
        bool NoWarn{};
        /** -Werror */
        bool WError{};
        /** -Wextra */
        bool WExtra{};
        /** -Xrender-internal-diagnostic-names */
        bool RenderInternalDiagnosticNames{};
        /** -Xwarning-level <diagnostic name>:(error|warning|disabled) */
        std::unordered_map<std::string, KotlinWarningLevel> WarningLevel;

#pragma endregion

#pragma region JVM

        /** -classpath <path:...> | -cp <path:...> */
        std::unordered_set<std::string> JvmClassPath;
        /** -d <path> */
        std::optional<std::string> JvmDestination;
        /** -include-runtime */
        bool JvmIncludeRuntime{};
        /** -jdk-home-path <path> */
        std::optional<std::string> JvmJdkHome;
        /** -Xjdk-release <version> */
        std::optional<std::string> JvmJdkRelease;
        /** -jvm-default (enable|no-compatibility|disable) */
        KotlinJvmDefault JvmDefault{};
        /** -jvm-target <version> */
        std::optional<std::string> JvmTarget;
        /** -java-parameters */
        bool JvmJavaParameters{};
        /** -module-name <name> */
        std::optional<std::string> JvmModuleName;
        /** -no-jdk */
        bool JvmNoJdk{};
        /** -no-reflect */
        bool JvmNoReflect{};
        /** -no-stdlib */
        bool JvmNoStdlib{};
        /** -script-templates <classname,...> */
        std::unordered_set<std::string> JvmScriptTemplates;
        /** -Xadd-modules <module,...> */
        std::unordered_set<std::string> JvmAddModules;
        /** -Xdump-directory path */
        std::optional<std::string> JvmDumpDirectory;
        /** -Xjvm-expose-boxed */
        bool JvmExposeBoxed{};
        /** -Xnullability-annotations \@<package name>:<report level> */
        std::unordered_map<std::string, KotlinJvmNullabilityAnnotationReportLevel> JvmNullabilityAnnotations;
        /** -Xjvm-enable-preview */
        bool JvmEnablePreview{};

#pragma endregion
    };
} // namespace kompose
