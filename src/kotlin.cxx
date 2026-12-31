#include <kotlin.hxx>
#include <process.hxx>

kompose::Process kompose::KotlinCommand::Build() const
{
    std::vector<std::string> args;
    args.insert(args.end(), Executable.begin(), Executable.end());

#pragma region Common

    if (ApiVersion)
    {
        args.emplace_back("-api-version");
        args.push_back(*ApiVersion);
    }
    if (KotlinHome)
    {
        args.emplace_back("-kotlin-home");
        args.push_back(*KotlinHome);
    }
    if (LanguageVersion)
    {
        args.emplace_back("-language-version");
        args.push_back(*LanguageVersion);
    }
    for (auto &entry : OptIn)
    {
        args.emplace_back("-opt-in");
        args.push_back(entry);
    }
    for (auto &[fst, snd] : PluginOptions)
    {
        args.emplace_back("-P");
        args.push_back(fst + '=' + snd);
    }
    if (Progressive)
        args.emplace_back("-progressive");
    if (Script)
        args.emplace_back("-script");
    if (Verbose)
        args.emplace_back("-verbose");
    if (AllowContractsOnMoreFunctions)
        args.emplace_back("-Xallow-contracts-on-more-functions");
    if (AllowConditionImpliesReturnsContracts)
        args.emplace_back("-Xallow-condition-implies-returns-contracts");
    if (AllowHoldsinContract)
        args.emplace_back("-Xallow-holdsin-contract");
    if (AllowReturnsResultOf)
        args.emplace_back("-Xallow-returns-result-of");
    if (AllowReifiedTypeInCatch)
        args.emplace_back("-Xallow-reified-type-in-catch");
    if (CollectionLiterals)
        args.emplace_back("-Xcollection-literals");
    for (auto &[fst, snd] : CompilerPluginOrder)
    {
        args.emplace_back("-X-compiler-plugin-order");
        args.push_back(fst + '>' + snd);
    }
    if (DataFlowBasedExhaustiveness)
        args.emplace_back("-Xdata-flow-based-exhaustiveness");
    if (ExplicitContextArguments)
        args.emplace_back("-Xexplicit-context-arguments");
    switch (KLibIrInliner)
    {
    case KotlinKLibIrInliner::None:
        break;
    case KotlinKLibIrInliner::Disabled:
        args.emplace_back("-Xklib-ir-inliner");
        args.emplace_back("disabled");
        break;
    case KotlinKLibIrInliner::Full:
        args.emplace_back("-Xklib-ir-inliner");
        args.emplace_back("full");
        break;
    }
    if (IntrinsicConstEvaluation)
        args.emplace_back("-Xintrinsic-const-evaluation");
    switch (NameBasedDestructuring)
    {
    case KotlinNameBasedDestructuring::None:
        break;
    case KotlinNameBasedDestructuring::OnlySyntax:
        args.emplace_back("-Xname-based-destructuring");
        args.emplace_back("only-syntax");
        break;
    case KotlinNameBasedDestructuring::NameMismatch:
        args.emplace_back("-Xname-based-destructuring");
        args.emplace_back("name-mismatch");
        break;
    case KotlinNameBasedDestructuring::Complete:
        args.emplace_back("-Xname-based-destructuring");
        args.emplace_back("complete");
        break;
    }
    switch (ReturnValueChecker)
    {
    case KotlinReturnValueChecker::None:
        break;
    case KotlinReturnValueChecker::Disable:
        args.emplace_back("-Xreturn-value-checker");
        args.emplace_back("disable");
        break;
    case KotlinReturnValueChecker::Check:
        args.emplace_back("-Xreturn-value-checker");
        args.emplace_back("check");
        break;
    case KotlinReturnValueChecker::Full:
        args.emplace_back("-Xreturn-value-checker");
        args.emplace_back("full");
        break;
    }
    if (NoWarn)
        args.emplace_back("-nowarn");
    if (WError)
        args.emplace_back("-Werror");
    if (WExtra)
        args.emplace_back("-Wextra");
    if (RenderInternalDiagnosticNames)
        args.emplace_back("-Xrender-internal-diagnostic-names");
    for (auto &[fst, snd] : WarningLevel)
    {
        std::string name;
        switch (snd)
        {
        case KotlinWarningLevel::Error:
            name = "error";
            break;
        case KotlinWarningLevel::Warning:
            name = "warning";
            break;
        case KotlinWarningLevel::Disabled:
            name = "disabled";
            break;
        }
        args.emplace_back("-Xwarning-level");
        args.push_back(fst + ':' + name);
    }

#pragma endregion

#pragma region JVM

    if (!JvmClassPath.empty())
    {
        args.emplace_back("-classpath");

        std::string path;
        for (auto it = JvmClassPath.begin(); it != JvmClassPath.end(); ++it)
        {
            if (it != JvmClassPath.begin())
                path += ':';
            path += *it;
        }
        args.push_back(std::move(path));
    }
    if (JvmDestination)
    {
        args.emplace_back("-d");
        args.push_back(*JvmDestination);
    }
    if (JvmIncludeRuntime)
        args.emplace_back("-include-runtime");
    if (JvmJdkHome)
    {
        args.emplace_back("-jdk-home");
        args.push_back(*JvmJdkHome);
    }
    if (JvmJdkRelease)
    {
        args.emplace_back("-jdk-release");
        args.push_back(*JvmJdkRelease);
    }
    switch (JvmDefault)
    {
    case KotlinJvmDefault::None:
        break;
    case KotlinJvmDefault::Enable:
        args.emplace_back("-jvm-default");
        args.emplace_back("enable");
        break;
    case KotlinJvmDefault::NoCompatibility:
        args.emplace_back("-jvm-default");
        args.emplace_back("no-compatibility");
        break;
    case KotlinJvmDefault::Disable:
        args.emplace_back("-jvm-default");
        args.emplace_back("disable");
        break;
    }
    if (JvmTarget)
    {
        args.emplace_back("-jvm-target");
        args.push_back(*JvmTarget);
    }
    if (JvmJavaParameters)
        args.emplace_back("-java-parameters");
    if (JvmModuleName)
    {
        args.emplace_back("-module-name");
        args.push_back(*JvmModuleName);
    }
    if (JvmNoJdk)
        args.emplace_back("-no-jdk");
    if (JvmNoReflect)
        args.emplace_back("-no-reflect");
    if (JvmNoStdlib)
        args.emplace_back("-no-stdlib");
    if (!JvmScriptTemplates.empty())
    {
        args.emplace_back("-script-templates");

        std::string templates;
        for (auto it = JvmScriptTemplates.begin(); it != JvmScriptTemplates.end(); ++it)
        {
            if (it != JvmScriptTemplates.begin())
                templates += ',';
            templates += *it;
        }
        args.push_back(std::move(templates));
    }
    if (!JvmAddModules.empty())
    {
        std::string modules = "-Xadd-modules=";
        for (auto it = JvmAddModules.begin(); it != JvmAddModules.end(); ++it)
        {
            if (it != JvmAddModules.begin())
                modules += ',';
            modules += *it;
        }
        args.push_back(std::move(modules));
    }
    if (JvmDumpDirectory)
    {
        args.emplace_back("-Xdump-directory");
        args.push_back(*JvmDumpDirectory);
    }
    if (JvmExposeBoxed)
        args.emplace_back("-Xjvm-expose-boxed");
    for (auto &[fst, snd] : JvmNullabilityAnnotations)
    {
        args.emplace_back("-Xnullability-annotations");

        std::string level;
        switch (snd)
        {
        case KotlinJvmNullabilityAnnotationReportLevel::Ignore:
            level = "ignore";
            break;
        case KotlinJvmNullabilityAnnotationReportLevel::Warn:
            level = "warn";
            break;
        case KotlinJvmNullabilityAnnotationReportLevel::Strict:
            level = "strict";
            break;
        }
        args.push_back('@' + fst + ':' + level);
    }
    if (JvmEnablePreview)
        args.emplace_back("-Xjvm-enable-preview");

#pragma endregion

    for (auto &input : Input)
        args.push_back(input);

    for (auto &arg : Extra)
        args.push_back(arg);

    return { .Args = std::move(args) };
}

void kompose::KotlinCommand::PushExtra(std::span<const std::string> extra)
{
    Extra.insert(Extra.end(), extra.begin(), extra.end());
}
