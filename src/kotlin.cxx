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
    for (const auto &entry : OptIn)
    {
        args.emplace_back("-opt-in");
        args.push_back(entry);
    }
    for (const auto &[fst, snd] : PluginOptions)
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
    for (const auto &[fst, snd] : CompilerPluginOrder)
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
    for (const auto &[fst, snd] : WarningLevel)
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
    if (MultiPlatform)
        args.emplace_back("-Xmulti-platform");
    for (const auto &entry : CommonSources)
        args.push_back("-Xcommon-sources=" + entry);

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
    for (const auto &[fst, snd] : JvmNullabilityAnnotations)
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

#pragma region JS

    if (!JsLibraries.empty())
    {
        std::string path;
        for (auto it = JsLibraries.begin(); it != JsLibraries.end(); ++it)
        {
            if (it != JsLibraries.begin())
                path += ':'; // TODO
            path += *it;
        }
        args.emplace_back("-libraries");
        args.push_back(path);
    }
    switch (JsMain)
    {
    case KotlinJsMain::None:
        break;
    case KotlinJsMain::Call:
        args.emplace_back("-main");
        args.emplace_back("call");
        break;
    case KotlinJsMain::NoCall:
        args.emplace_back("-main");
        args.emplace_back("noCall");
        break;
    }
    if (JsMetaInfo)
        args.emplace_back("-meta-info");
    switch (JsModuleKind)
    {
    case KotlinJsModuleKind::None:
        break;
    case KotlinJsModuleKind::Umd:
        args.emplace_back("-module-kind");
        args.emplace_back("umd");
        break;
    case KotlinJsModuleKind::CommonJs:
        args.emplace_back("-module-kind");
        args.emplace_back("commonjs");
        break;
    case KotlinJsModuleKind::Amd:
        args.emplace_back("-module-kind");
        args.emplace_back("amd");
        break;
    case KotlinJsModuleKind::Plain:
        args.emplace_back("-module-kind");
        args.emplace_back("plain");
        break;
    }
    if (JsNoStdlib)
        args.emplace_back("-no-stdlib");
    if (JsOutput)
    {
        args.emplace_back("-output");
        args.push_back(*JsOutput);
    }
    if (JsOutputPostfix)
    {
        args.emplace_back("-output-postfix");
        args.push_back(*JsOutputPostfix);
    }
    if (JsOutputPrefix)
    {
        args.emplace_back("-output-prefix");
        args.push_back(*JsOutputPrefix);
    }
    if (JsSourceMap)
        args.emplace_back("-source-map");
    if (!JsSourceMapBaseDirs.empty())
    {
        std::string dirs;
        for (auto it = JsSourceMapBaseDirs.begin(); it != JsSourceMapBaseDirs.end(); ++it)
        {
            if (it != JsSourceMapBaseDirs.begin())
                dirs += ':'; // TODO
            dirs += *it;
        }
        args.emplace_back("-source-map-base-dirs");
        args.push_back(dirs);
    }
    switch (JsSourceMapEmbedSources)
    {
    case KotlinJsSourceMapEmbedSources::None:
        break;
    case KotlinJsSourceMapEmbedSources::Always:
        args.emplace_back("-source-map-embed-sources");
        args.emplace_back("always");
        break;
    case KotlinJsSourceMapEmbedSources::Never:
        args.emplace_back("-source-map-embed-sources");
        args.emplace_back("never");
        break;
    case KotlinJsSourceMapEmbedSources::Inlining:
        args.emplace_back("-source-map-embed-sources");
        args.emplace_back("inlining");
        break;
    }
    switch (JsSourceMapNamesPolicy)
    {
    case KotlinJsSourceMapNamesPolicy::None:
        break;
    case KotlinJsSourceMapNamesPolicy::SimpleNames:
        args.emplace_back("-source-map-names-policy");
        args.emplace_back("simple-names");
        break;
    case KotlinJsSourceMapNamesPolicy::FullyQualifiedNames:
        args.emplace_back("-source-map-names-policy");
        args.emplace_back("fully-qualified-names");
        break;
    case KotlinJsSourceMapNamesPolicy::No:
        args.emplace_back("-source-map-names-policy");
        args.emplace_back("no");
        break;
    }
    if (JsSourceMapPrefix)
    {
        args.emplace_back("-source-map-prefix");
        args.push_back(*JsSourceMapPrefix);
    }
    if (JsTarget)
    {
        args.emplace_back("-target");
        args.push_back(*JsTarget);
    }
    if (JsEnableImplementingInterfacesFromTypeScript)
        args.emplace_back("-Xenable-implementing-interfaces-from-typescript");
    if (JsEsLongAsBigint)
        args.emplace_back("-Xes-long-as-bigint");

#pragma endregion

#pragma region Native

    if (NativeEnableAssertions)
        args.emplace_back("-enable-assertions");
    if (NativeEntry)
    {
        args.emplace_back("-entry");
        args.push_back(*NativeEntry);
    }
    if (NativeEmitDebugInformation)
        args.emplace_back("-g");
    if (NativeGenerateTestRunner)
        args.emplace_back("-generate-test-runner");
    if (NativeGenerateNoExitTestRunner)
        args.emplace_back("-generate-no-exit-test-runner");
    for (const auto &entry : NativeIncludeBinaries)
    {
        args.emplace_back("-include-binary");
        args.push_back(entry);
    }
    for (const auto &entry : NativeLibraries)
    {
        args.emplace_back("-library");
        args.push_back(entry);
    }
    if (NativeLibraryVersion)
    {
        args.emplace_back("-library-version");
        args.push_back(*NativeLibraryVersion);
    }
    for (const auto &entry : NativeLinkerOptions)
    {
        args.emplace_back("-linker-option");
        args.push_back(entry);
    }
    if (NativeManifest)
    {
        args.emplace_back("-manifest");
        args.push_back(*NativeManifest);
    }
    if (NativeModuleName)
    {
        args.emplace_back("-module-name");
        args.push_back(*NativeModuleName);
    }
    for (const auto &entry : NativeBitcodeLibraries)
    {
        args.emplace_back("-native-library");
        args.push_back(entry);
    }
    if (NativeNoDefaultLibs)
        args.emplace_back("-no-default-libs");
    if (NativeNoMain)
        args.emplace_back("-nomain");
    if (NativeNoPack)
        args.emplace_back("-nopack");
    if (NativeNoStdlib)
        args.emplace_back("-nostdlib");
    if (NativeOptimize)
        args.emplace_back("-opt");
    if (NativeOutput)
    {
        args.emplace_back("-output");
        args.push_back(*NativeOutput);
    }
    switch (NativeProduce)
    {
    case KotlinNativeProduce::None:
        break;
    case KotlinNativeProduce::Program:
        args.emplace_back("-produce");
        args.emplace_back("program");
        break;
    case KotlinNativeProduce::Static:
        args.emplace_back("-produce");
        args.emplace_back("static");
        break;
    case KotlinNativeProduce::Dynamic:
        args.emplace_back("-produce");
        args.emplace_back("dynamic");
        break;
    case KotlinNativeProduce::Framework:
        args.emplace_back("-produce");
        args.emplace_back("framework");
        break;
    case KotlinNativeProduce::Library:
        args.emplace_back("-produce");
        args.emplace_back("library");
        break;
    case KotlinNativeProduce::Bitcode:
        args.emplace_back("-produce");
        args.emplace_back("bitcode");
        break;
    }
    for (const auto &entry : NativeRepos)
    {
        args.emplace_back("-repo");
        args.push_back(entry);
    }
    if (NativeTarget)
    {
        args.emplace_back("-target");
        args.push_back(*NativeTarget);
    }
    if (NativeCcallMode)
        args.emplace_back("-Xccall-mode");
    for (const auto &[fst, snd] : NativeOverrideKonanProperties)
        args.push_back(std::format("-Xoverride-konan-properties=min.version.{}={}", fst, snd));

#pragma endregion

    for (auto &arg : Extra)
        args.push_back(arg);

    for (auto &input : Input)
        args.push_back(input);

    return { .Args = std::move(args) };
}

void kompose::KotlinCommand::PushExtra(std::span<const std::string> extra)
{
    Extra.insert(Extra.end(), extra.begin(), extra.end());
}
