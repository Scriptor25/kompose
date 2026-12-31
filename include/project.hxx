#pragma once

#include <config.hxx>
#include <maven.hxx>

#include <json/json.hxx>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace kompose
{
    struct Project;
    struct Module;

    struct Dependency
    {
        std::unordered_set<const Module *> Modules;
        std::unordered_set<MavenCoordinate> Maven;
        std::unordered_set<MavenCoordinate> Tree;
    };

    struct KotlinCompiler
    {
        KotlinCompilerPlatform Platform{};
        CommonCompilerConfigData Common;

        std::variant<
            EmptyCompilerConfigData,
            JvmCompilerConfigData,
            JsCompilerConfigData,
            NativeCompilerConfigData
        > Data;
    };

    struct SourceSet
    {
        const Module *Parent;

        std::string Id;

        std::filesystem::path Source;
        std::filesystem::path Build;

        Dependency Common;
        Dependency Compile;
        Dependency Runtime;

        KotlinCompiler Compiler;

        bool Test;
        std::unordered_set<const SourceSet *> Include;
    };

    struct ApplicationModuleData
    {
        std::string Main;
    };

    struct LibraryModuleData
    {
        bool IncludeSources;
    };

    struct Module
    {
        SourceSet &operator[](const std::string &name);
        const SourceSet &operator[](const std::string &name) const;

        [[nodiscard]] std::unordered_set<const SourceSet *> GetSourceSets(bool test) const;

        const Project *Parent;

        std::string Id;
        std::filesystem::path Path;

        ModuleType Type;

        std::filesystem::path Source;
        std::filesystem::path Build;

        MavenCoordinate Artifact;

        std::unordered_map<std::string, SourceSet> SourceSets;

        std::variant<ApplicationModuleData, LibraryModuleData> Data;
    };

    struct Project
    {
        struct iterator
        {
            bool operator==(const iterator &other) const;

            iterator &operator++();

            const Module &operator*() const;

            std::unordered_map<std::string, Module>::const_iterator base;
        };

        Module &operator[](const std::string &id);
        const Module &operator[](const std::string &id) const;

        iterator find(const std::string &id) const;

        iterator begin() const;
        iterator end() const;

        std::string Id;
        std::filesystem::path Path;

        RepositoriesConfig Repositories;

        std::unordered_map<std::string, Module> Modules;
    };
} // namespace kompose

template<>
struct data::serializer<json::node, kompose::Project>
{
    static void to_data(
        json::node &node,
        const kompose::Project &value);
};

template<>
struct data::serializer<json::node, kompose::Module>
{
    static void to_data(
        json::node &node,
        const kompose::Module &value);
};

template<>
struct data::serializer<json::node, std::filesystem::path>
{
    static void to_data(
        json::node &node,
        const std::filesystem::path &value);
};

template<>
struct data::serializer<json::node, kompose::ModuleType>
{
    static void to_data(
        json::node &node,
        const kompose::ModuleType &value);
};

template<>
struct data::serializer<json::node, kompose::SourceSet>
{
    static void to_data(
        json::node &node,
        const kompose::SourceSet &value);
};

template<>
struct data::serializer<json::node, kompose::ApplicationModuleData>
{
    static void to_data(
        json::node &node,
        const kompose::ApplicationModuleData &value);
};

template<>
struct data::serializer<json::node, kompose::LibraryModuleData>
{
    static void to_data(
        json::node &node,
        const kompose::LibraryModuleData &value);
};

template<>
struct data::serializer<json::node, kompose::Dependency>
{
    static void to_data(
        json::node &node,
        const kompose::Dependency &value);
};

template<>
struct data::serializer<json::node, const kompose::SourceSet *>
{
    static void to_data(
        json::node &node,
        const kompose::SourceSet *value);
};

template<>
struct data::serializer<json::node, const kompose::Module *>
{
    static void to_data(
        json::node &node,
        const kompose::Module *value);
};

template<>
struct data::serializer<json::node, kompose::MavenCoordinate>
{
    static void to_data(
        json::node &node,
        const kompose::MavenCoordinate &value);
};

template<>
struct data::serializer<json::node, kompose::RepositoriesConfig>
{
    static void to_data(
        json::node &node,
        const kompose::RepositoriesConfig &value);
};

template<>
struct data::serializer<json::node, kompose::KotlinCompiler>
{
    static void to_data(
        json::node &node,
        const kompose::KotlinCompiler &value);
};

template<>
struct data::serializer<json::node, kompose::CommonCompilerConfigData>
{
    static void to_data(
        json::node &node,
        const kompose::CommonCompilerConfigData &value);
};

template<>
struct data::serializer<json::node, kompose::EmptyCompilerConfigData>
{
    static void to_data(
        json::node &node,
        const kompose::EmptyCompilerConfigData &value);
};

template<>
struct data::serializer<json::node, kompose::JvmCompilerConfigData>
{
    static void to_data(
        json::node &node,
        const kompose::JvmCompilerConfigData &value);
};

template<>
struct data::serializer<json::node, kompose::JsCompilerConfigData>
{
    static void to_data(
        json::node &node,
        const kompose::JsCompilerConfigData &value);
};

template<>
struct data::serializer<json::node, kompose::NativeCompilerConfigData>
{
    static void to_data(
        json::node &node,
        const kompose::NativeCompilerConfigData &value);
};

template<>
struct data::serializer<json::node, const char *>
{
    static void to_data(
        json::node &node,
        const char *value);
};

template<>
struct data::serializer<json::node, kompose::KotlinJvmDefault>
{
    static void to_data(
        json::node &node,
        const kompose::KotlinJvmDefault &value);
};

template<>
struct data::serializer<json::node, kompose::KotlinJvmNullabilityAnnotationReportLevel>
{
    static void to_data(
        json::node &node,
        const kompose::KotlinJvmNullabilityAnnotationReportLevel &value);
};
