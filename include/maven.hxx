#pragma once

#include <xml/xml.hxx>

#include <data/serializer.hxx>

#include <toolkit/result.hxx>

#include <filesystem>
#include <functional>
#include <maven.hxx>

namespace http
{
    class client;
}

namespace kompose
{
    struct Project;

    struct MavenDocument;
    struct MavenDocumentPool;

    enum class MavenResolveScope
    {
        All,
        Common,
        OnlyCommon,
        Compile,
        OnlyCompile,
        Runtime,
        OnlyRuntime,
    };

    struct MavenCoordinate
    {
        bool operator==(const MavenCoordinate &other) const;

        [[nodiscard]] std::filesystem::path locate() const;

        [[nodiscard]] std::string format() const;

        [[nodiscard]] std::string get_filename(const std::string &extension) const;
        [[nodiscard]] std::string get_filename(const std::string &classifier, const std::string &extension) const;

        [[nodiscard]] toolkit::result<std::filesystem::path> resolve_file_direct(
            const Project &project,
            const http::client &client,
            const std::string &filename,
            bool *resolved = nullptr) const;
        [[nodiscard]] toolkit::result<std::filesystem::path> resolve_file(
            const Project &project,
            const http::client &client,
            bool with_classifier,
            const std::string &extension,
            bool *resolved = nullptr) const;
        [[nodiscard]] toolkit::result<std::filesystem::path> resolve_file_ex(
            const Project &project,
            const http::client &client,
            const std::string &classifier,
            const std::string &extension,
            bool *resolved = nullptr) const;

        [[nodiscard]] toolkit::result<MavenDocument> resolve_pom(
            const Project &project,
            const http::client &client) const;

        std::string Group;
        std::string Artifact;
        std::string Version;
        std::optional<std::string> Classifier;
        std::string Packaging = "jar";
    };

    enum class MavenDependencyScope : uint8_t
    {
        Compile  = 1 << 0,
        Provided = 1 << 1,
        Runtime  = 1 << 2,
        Test     = 1 << 3,
        System   = 1 << 4,
        Import   = 1 << 5,
    };

    uint8_t operator|(uint8_t a, MavenDependencyScope b);
    uint8_t operator|(MavenDependencyScope a, uint8_t b);
    uint8_t operator|(MavenDependencyScope a, MavenDependencyScope b);

    uint8_t operator&(uint8_t a, MavenDependencyScope b);
    uint8_t operator&(MavenDependencyScope a, uint8_t b);
    uint8_t operator&(MavenDependencyScope a, MavenDependencyScope b);

    struct MavenDocumentParent
    {
        std::string Group;
        std::string Artifact;
        std::string Version;
    };

    struct MavenDocumentDependencyExclusion
    {
        std::string Group;
        std::string Artifact;
    };

    struct MavenDocumentDependency
    {
        std::string Group;
        std::string Artifact;
        std::optional<std::string> Version;
        std::optional<std::string> Classifier;
        std::optional<std::string> Type;
        std::optional<MavenDependencyScope> Scope;
        std::optional<std::string> SystemPath;
        std::optional<bool> Optional;

        std::vector<MavenDocumentDependencyExclusion> Exclusions;
    };

    struct MavenDocumentProfileActivationByDefault
    {
        bool Value{};
    };

    struct MavenDocumentProfileActivationByJdk
    {
        std::string Value;
    };

    struct MavenDocumentProfileActivationByOs
    {
        std::optional<std::string> Name;
        std::optional<std::string> Family;
        std::optional<std::string> Arch;
        std::optional<std::string> Version;
    };

    struct MavenDocumentProfileActivationByProperty
    {
        std::string Name;
        std::optional<std::string> Value;
    };

    struct MavenDocumentProfileActivationByFile
    {
        std::optional<std::string> Exists;
        std::optional<std::string> Missing;
    };

    struct MavenDocumentProfileActivation
    {
        std::vector<
            std::variant<
                MavenDocumentProfileActivationByDefault,
                MavenDocumentProfileActivationByJdk,
                MavenDocumentProfileActivationByOs,
                MavenDocumentProfileActivationByProperty,
                MavenDocumentProfileActivationByFile
            >
        > By;
    };

    struct MavenDocumentProfile
    {
        std::string Id;

        MavenDocumentProfileActivation Activation;

        std::vector<std::string> Modules;

        std::vector<MavenDocumentDependency> DependencyManagement;
        std::vector<MavenDocumentDependency> Dependencies;

        std::unordered_map<std::string, std::string> Properties;
    };

    struct MavenDocument
    {
        std::optional<std::string> Group;
        std::optional<std::string> Artifact;
        std::optional<std::string> Version;

        std::string Packaging = "jar";

        std::vector<std::string> Modules;

        std::optional<MavenDocumentParent> Parent;

        std::vector<MavenDocumentDependency> DependencyManagement;
        std::vector<MavenDocumentDependency> Dependencies;

        std::vector<MavenDocumentProfile> Profiles;

        std::unordered_map<std::string, std::string> Properties;
    };

    struct MavenEffectiveDocument
    {
        std::optional<std::string> Group;
        std::optional<std::string> Artifact;
        std::optional<std::string> Version;

        std::string Packaging = "jar";

        std::vector<std::string> Modules;

        std::optional<MavenDocumentParent> Parent;

        std::vector<MavenDocumentDependency> DependencyManagement;
        std::vector<MavenDocumentDependency> Dependencies;

        std::unordered_map<std::string, std::string> Properties;
    };

    struct MavenProfileActivationContext
    {
        std::unordered_set<std::string> OsName;
        std::unordered_set<std::string> OsFamily;
        std::unordered_set<std::string> OsArch;
        std::unordered_set<std::string> OsVersion;

        std::string JdkVersion;

        std::filesystem::path BaseDirectory;

        std::unordered_map<std::string, std::string> Properties;

        std::unordered_set<std::string> ActiveProfiles;
        std::unordered_set<std::string> InactiveProfiles;
    };

    struct MavenDocumentPool
    {
        [[nodiscard]] toolkit::result<const MavenDocument *> GetDocument(
            const MavenCoordinate &coordinate) const;

        [[nodiscard]] toolkit::result<const MavenEffectiveDocument *> GetEffectiveDocument(
            const MavenCoordinate &coordinate) const;
        [[nodiscard]] toolkit::result<const MavenEffectiveDocument *> GetEffectiveDocument(
            const MavenDocument &self,
            const MavenProfileActivationContext &context) const;

        [[nodiscard]] toolkit::result<MavenCoordinate> GetCoordinate(
            const auto &self,
            const MavenDocumentParent &parent) const;
        [[nodiscard]] toolkit::result<MavenCoordinate> GetCoordinate(
            const auto &self,
            const MavenDocumentDependency &dependency,
            bool skip_managed = false) const;

        [[nodiscard]] toolkit::result<MavenCoordinate> GetCoordinate(
            const auto &self) const;

        [[nodiscard]] toolkit::result<const MavenDocument *> GetParent(
            const MavenDocument &self) const;
        [[nodiscard]] toolkit::result<const MavenEffectiveDocument *> GetParent(
            const MavenEffectiveDocument &self) const;

        [[nodiscard]] toolkit::result<std::string> Interpolate(
            const auto &self,
            const std::string &value) const;
        [[nodiscard]] toolkit::result<std::optional<std::string>> Interpolate(
            const auto &self,
            const std::optional<std::string> &value) const;

        [[nodiscard]] toolkit::result<std::string> GetProperty(
            const auto &self,
            const std::string &key) const;

        [[nodiscard]] toolkit::result<std::unordered_set<const MavenEffectiveDocument *>> GetDependencies(
            const MavenEffectiveDocument &self,
            uint8_t scopes) const;

        [[nodiscard]] toolkit::result<std::optional<MavenCoordinate>> FindManagedDependency(
            const MavenEffectiveDocument &self,
            const MavenDocumentDependency &dependency) const;

        std::vector<MavenDocument> Documents;
        mutable std::vector<MavenEffectiveDocument> EffectiveDocuments;
    };

    bool MatchesProfileConditions(
        const MavenDocumentProfile &profile,
        const MavenProfileActivationContext &context,
        bool with_default);
    std::vector<const MavenDocumentProfile *> GetActiveProfiles(
        const MavenDocument &document,
        const MavenProfileActivationContext &context);

    [[nodiscard]] toolkit::result<MavenEffectiveDocument> BuildEffectiveDocument(
        const MavenDocument &document,
        const MavenProfileActivationContext &context);

    [[nodiscard]] toolkit::result<std::unordered_set<std::filesystem::path>> resolve(
        const Project &project,
        const http::client &client,
        MavenResolveScope scope,
        const std::unordered_set<MavenCoordinate> &coordinates,
        bool with_sources = false,
        const std::function<void (std::size_t, std::size_t)> &progress = {});

    [[nodiscard]] toolkit::result<std::unordered_set<MavenCoordinate>> resolve_tree(
        const Project &project,
        const http::client &client,
        MavenResolveScope scope,
        const std::unordered_set<MavenCoordinate> &coordinates,
        const std::function<void (std::size_t, std::size_t)> &progress = {});
}

template<>
struct std::hash<kompose::MavenCoordinate>
{
    [[nodiscard]] static std::size_t combine(const std::size_t a, const std::size_t b) noexcept
    {
        return a ^ (b << 1);
    }

    [[nodiscard]] std::size_t operator()(const kompose::MavenCoordinate &value) const noexcept
    {
        const auto h1 = std::hash<std::string>()(value.Group);
        const auto h2 = std::hash<std::string>()(value.Artifact);
        const auto h3 = std::hash<std::string>()(value.Version);
        const auto h4 = std::hash<std::optional<std::string>>()(value.Classifier);
        const auto h5 = std::hash<std::optional<std::string>>()(value.Packaging);

        return combine(h1, combine(h2, combine(h3, combine(h4, h5))));
    }
};

namespace data
{
    template<>
    struct serializer<xml::node, kompose::MavenDocument>
    {
        static bool from_data(const xml::node &node, kompose::MavenDocument &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocument>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocument &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentParent>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentParent &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentDependency>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentDependency &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentDependencyExclusion>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentDependencyExclusion &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDependencyScope>
    {
        static bool from_data(const xml::element &element, kompose::MavenDependencyScope &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfile>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfile &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivation>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivation &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivationByDefault>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivationByDefault &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivationByJdk>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivationByJdk &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivationByOs>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivationByOs &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivationByProperty>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivationByProperty &value);
    };

    template<>
    struct serializer<xml::element, kompose::MavenDocumentProfileActivationByFile>
    {
        static bool from_data(const xml::element &element, kompose::MavenDocumentProfileActivationByFile &value);
    };
}
