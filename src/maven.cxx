#include <maven.hxx>
#include <project.hxx>
#include <version.hxx>

#include <xml/xml.hxx>

#include <http/client.hxx>
#include <http/http.hxx>

#include <toolkit/string.hxx>

#include <fstream>
#include <queue>

bool kompose::MavenCoordinate::operator==(const MavenCoordinate &other) const
{
    return Group == other.Group
           && Artifact == other.Artifact
           && Version == other.Version
           && Classifier == other.Classifier
           && Packaging == other.Packaging;
}

std::filesystem::path kompose::MavenCoordinate::locate() const
{
    std::filesystem::path path;

    for (const auto segments = toolkit::split(Group, '.'); const auto &segment : segments)
        path /= segment;

    path /= Artifact;
    path /= Version;

    return path;
}

std::string kompose::MavenCoordinate::format() const
{
    return std::format(
        "{}:{}:{}:{}:{}",
        Group,
        Artifact,
        Version,
        Classifier.value_or(std::string{}),
        Packaging);
}

std::string kompose::MavenCoordinate::get_filename(const std::string &extension) const
{
    return Artifact + '-' + Version + '.' + extension;
}

std::string kompose::MavenCoordinate::get_filename(const std::string &classifier, const std::string &extension) const
{
    return Artifact + '-' + Version + '-' + classifier + '.' + extension;
}

toolkit::result<std::filesystem::path> kompose::MavenCoordinate::resolve_file_direct(
    const Project &project,
    const http::client &client,
    const std::string &filename,
    bool *resolved) const
{
    auto path = locate() / filename;

    auto local_path = project.Path / "repository" / path;

    if (std::filesystem::exists(local_path))
    {
        if (resolved)
            *resolved = true;
        return local_path;
    }

    if (std::error_code ec; std::filesystem::create_directories(local_path.parent_path(), ec), ec)
        return toolkit::make_error(
            "failed to create directory '{}': {} ({})",
            local_path.parent_path().string(),
            ec.message(),
            ec.value());

    auto file_resolved = false;
    for (const auto &repository : project.Repositories.Maven)
    {
        if (repository == "local")
        {
            const auto *home = getenv("HOME");
            const auto remote_path = std::filesystem::path(home) / ".m2" / "repository" / path;

            if (!std::filesystem::exists(remote_path))
                continue;

            if (std::error_code ec; std::filesystem::copy_file(
                                        remote_path,
                                        local_path,
                                        std::filesystem::copy_options::overwrite_existing,
                                        ec), ec)
                return toolkit::make_error(
                    "failed to copy file from '{}' to '{}': {} ({})",
                    remote_path.string(),
                    local_path.string(),
                    ec.message(),
                    ec.value());

            file_resolved = true;
            break;
        }

        const auto remote_path = repository / path;

        std::ofstream stream(local_path, std::ios::binary);
        http::response_t response
        {
            .body = &stream,
        };

        if (auto res = client.fetch_with_redirects(
            {
                .method   = http::method::get,
                .location = http::url::parse(remote_path.string()),
                .headers  = {},
                .body     = nullptr,
            },
            response); !res)
        {
            stream.close();
            std::filesystem::remove(local_path);
            return res;
        }

        if (response.code == http::status_code::not_found)
        {
            stream.close();
            std::filesystem::remove(local_path);
            continue;
        }

        if (!http::is_success(response.code))
        {
            stream.close();
            std::filesystem::remove(local_path);
            return toolkit::make_error(
                "failed to get file '{}' from repository '{}': {} ({})",
                path.string(),
                repository,
                response.message,
                response.code);
        }

        file_resolved = true;
        break;
    }

    if (!resolved && !file_resolved)
        return toolkit::make_error("failed to resolve '{}' ({})", format(), filename);

    if (resolved)
        *resolved = file_resolved;
    return local_path;
}

toolkit::result<std::filesystem::path> kompose::MavenCoordinate::resolve_file(
    const Project &project,
    const http::client &client,
    const bool with_classifier,
    const std::string &extension,
    bool *resolved) const
{
    const auto filename = with_classifier && Classifier
                              ? get_filename(*Classifier, extension)
                              : get_filename(extension);

    return resolve_file_direct(project, client, filename, resolved);
}

toolkit::result<std::filesystem::path> kompose::MavenCoordinate::resolve_file_ex(
    const Project &project,
    const http::client &client,
    const std::string &classifier,
    const std::string &extension,
    bool *resolved) const
{
    return resolve_file_direct(project, client, get_filename(classifier, extension), resolved);
}

toolkit::result<kompose::MavenDocument> kompose::MavenCoordinate::resolve_pom(
    const Project &project,
    const http::client &client) const
{
    std::filesystem::path local_path;
    if (auto res = resolve_file(
                       project,
                       client,
                       false,
                       "pom"
                   ) >> local_path; !res)
        return res;

    std::ifstream stream(local_path, std::ios::binary);

    xml::node node;
    stream >> node;

    if (!node)
        return toolkit::make_error("failed to parse maven document");

    MavenDocument document;
    if (!(node >> document))
        return toolkit::make_error("failed to parse maven document");

    return document;
}

uint8_t kompose::operator|(const uint8_t a, MavenDependencyScope b)
{
    return a | static_cast<uint8_t>(b);
}

uint8_t kompose::operator|(MavenDependencyScope a, const uint8_t b)
{
    return static_cast<uint8_t>(a) | b;
}

uint8_t kompose::operator|(MavenDependencyScope a, MavenDependencyScope b)
{
    return static_cast<uint8_t>(a) | static_cast<uint8_t>(b);
}

uint8_t kompose::operator&(const uint8_t a, MavenDependencyScope b)
{
    return a & static_cast<uint8_t>(b);
}

uint8_t kompose::operator&(MavenDependencyScope a, const uint8_t b)
{
    return static_cast<uint8_t>(a) & b;
}

uint8_t kompose::operator&(MavenDependencyScope a, MavenDependencyScope b)
{
    return static_cast<uint8_t>(a) & static_cast<uint8_t>(b);
}

toolkit::result<const kompose::MavenDocument *> kompose::MavenDocumentPool::GetDocument(
    const MavenCoordinate &coordinate) const
{
    for (const auto &document : Documents)
    {
        MavenCoordinate document_coordinate;
        if (auto res = GetCoordinate(document) >> document_coordinate; !res)
            return res;

        if (document_coordinate.Group != coordinate.Group)
            continue;
        if (document_coordinate.Artifact != coordinate.Artifact)
            continue;
        if (document_coordinate.Version != coordinate.Version)
            continue;

        return &document;
    }

    return nullptr;
}

toolkit::result<const kompose::MavenEffectiveDocument *> kompose::MavenDocumentPool::GetEffectiveDocument(
    const MavenCoordinate &coordinate) const
{
    for (const auto &document : EffectiveDocuments)
    {
        MavenCoordinate document_coordinate;
        if (auto res = GetCoordinate(document) >> document_coordinate; !res)
            return res;

        if (document_coordinate.Group != coordinate.Group)
            continue;
        if (document_coordinate.Artifact != coordinate.Artifact)
            continue;
        if (document_coordinate.Version != coordinate.Version)
            continue;

        return &document;
    }

    return nullptr;
}

toolkit::result<const kompose::MavenEffectiveDocument *> kompose::MavenDocumentPool::GetEffectiveDocument(
    const MavenDocument &self,
    const MavenProfileActivationContext &context) const
{
    MavenCoordinate coordinate;
    if (auto res = GetCoordinate(self) >> coordinate; !res)
        return res;

    const MavenEffectiveDocument *document;
    if (auto res = GetEffectiveDocument(coordinate) >> document; !res)
        return res;

    if (document)
        return document;

    MavenEffectiveDocument effective;
    if (auto res = BuildEffectiveDocument(self, context) >> effective; !res)
        return res;

    EffectiveDocuments.push_back(std::move(effective));
    return &EffectiveDocuments.back();
}

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocumentPool::GetCoordinate(
    const auto &self,
    const MavenDocumentParent &parent) const
{
    std::string group;
    if (auto res = Interpolate(self, parent.Group) >> group; !res)
        return res;

    std::string artifact;
    if (auto res = Interpolate(self, parent.Artifact) >> artifact; !res)
        return res;

    std::string version;
    if (auto res = Interpolate(self, parent.Version) >> version; !res)
        return res;

    return MavenCoordinate
    {
        .Group    = std::move(group),
        .Artifact = std::move(artifact),
        .Version  = std::move(version),
    };
}

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocumentPool::GetCoordinate(
    const auto &self,
    const MavenDocumentDependency &dependency,
    bool skip_managed) const
{
    MavenDocumentDependency interpolated
    {
        .Scope      = dependency.Scope,
        .SystemPath = dependency.SystemPath,
        .Optional   = dependency.Optional,
        .Exclusions = dependency.Exclusions,
    };

    if (auto res = Interpolate(self, dependency.Group) >> interpolated.Group; !res)
        return res;

    if (auto res = Interpolate(self, dependency.Artifact) >> interpolated.Artifact; !res)
        return res;

    if (auto res = Interpolate(self, dependency.Version) >> interpolated.Version; !res)
        return res;

    if (auto res = Interpolate(self, dependency.Classifier) >> interpolated.Classifier; !res)
        return res;

    if (auto res = Interpolate(self, dependency.Type) >> interpolated.Type; !res)
        return res;

    if (!skip_managed && !interpolated.Version)
    {
        std::optional<MavenCoordinate> managed;
        if (auto res = FindManagedDependency(self, interpolated) >> managed; !res)
            return res;

        if (!managed)
            return toolkit::make_error(
                "missing version for maven dependency '{}:{}'",
                interpolated.Group,
                interpolated.Artifact);

        interpolated.Version = managed->Version;
    }

    if (!skip_managed && !interpolated.Version)
        return toolkit::make_error("missing interpolated version");

    return MavenCoordinate
    {
        .Group      = std::move(interpolated.Group),
        .Artifact   = std::move(interpolated.Artifact),
        .Version    = std::move(interpolated.Version.value_or("none")),
        .Classifier = std::move(interpolated.Classifier),
        .Packaging  = std::move(interpolated.Type.value_or("jar")),
    };
}

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocumentPool::GetCoordinate(
    const auto &self) const
{
    std::optional<MavenCoordinate> parent;
    if (self.Parent)
    {
        MavenCoordinate coordinate;
        if (auto res = GetCoordinate(self, *self.Parent) >> coordinate; !res)
            return res;

        parent = std::move(coordinate);
    }

    std::string group;
    if (self.Group)
    {
        if (auto res = Interpolate(self, *self.Group) >> group; !res)
            return res;
    }
    else if (parent)
        group = parent->Group;
    else
        return toolkit::make_error("missing maven document group");

    std::string artifact;
    if (self.Artifact)
    {
        if (auto res = Interpolate(self, *self.Artifact) >> artifact; !res)
            return res;
    }
    else if (parent)
        artifact = parent->Artifact;
    else
        return toolkit::make_error("missing maven document artifact");

    std::string version;
    if (self.Version)
    {
        if (auto res = Interpolate(self, *self.Version) >> version; !res)
            return res;
    }
    else if (parent)
        version = parent->Version;
    else
        return toolkit::make_error("missing maven document version");

    std::string packaging;
    if (auto res = Interpolate(self, self.Packaging) >> packaging; !res)
        return res;

    return MavenCoordinate
    {
        .Group     = std::move(group),
        .Artifact  = std::move(artifact),
        .Version   = std::move(version),
        .Packaging = std::move(packaging),
    };
}

toolkit::result<const kompose::MavenDocument *> kompose::MavenDocumentPool::GetParent(
    const MavenDocument &self) const
{
    if (!self.Parent)
        return nullptr;

    MavenCoordinate parent_coordinate;
    if (auto res = GetCoordinate(self, *self.Parent) >> parent_coordinate; !res)
        return res;

    return GetDocument(parent_coordinate);
}

toolkit::result<const kompose::MavenEffectiveDocument *> kompose::MavenDocumentPool::GetParent(
    const MavenEffectiveDocument &self) const
{
    if (!self.Parent)
        return nullptr;

    MavenCoordinate parent_coordinate;
    if (auto res = GetCoordinate(self, *self.Parent) >> parent_coordinate; !res)
        return res;

    return GetEffectiveDocument(parent_coordinate);
}

toolkit::result<std::string> kompose::MavenDocumentPool::Interpolate(
    const auto &self,
    const std::string &value) const
{
    std::string result;

    for (std::size_t i = 0; i < value.size();)
    {
        if (value[i] != '$' || i + 1 >= value.size() || value[i + 1] != '{')
        {
            result += value[i++];
            continue;
        }

        const auto end = value.find('}', i + 2);
        if (end == std::string::npos)
        {
            result.append(value, i, std::string::npos);
            break;
        }

        const auto key = value.substr(i + 2, end - (i + 2));
        if (key.empty())
        {
            result.append(value, i, end - i + 1);
            i = end + 1;
            continue;
        }

        std::string replacement;
        if (auto res = GetProperty(self, key) >> replacement; !res)
            return res;

        if (auto res = Interpolate(self, replacement) >> replacement; !res)
            return res;

        result += replacement;
        i = end + 1;
    }

    return result;
}

toolkit::result<std::optional<std::string>> kompose::MavenDocumentPool::Interpolate(
    const auto &self,
    const std::optional<std::string> &value) const
{
    if (!value)
        return std::optional<std::string>();

    std::string result;
    if (auto res = Interpolate(self, *value) >> result; !res)
        return res;

    return std::optional(std::move(result));
}

toolkit::result<std::string> kompose::MavenDocumentPool::GetProperty(
    const auto &self,
    const std::string &key) const
{
    if (const auto it = self.Properties.find(key); it != self.Properties.end())
        return it->second;

    auto parent_res = GetParent(self);
    if (!parent_res)
        return parent_res;

    if (*parent_res)
        return GetProperty(**parent_res, key);

    return toolkit::make_error("undefined property '{}'", key);
}

toolkit::result<
    std::unordered_set<const kompose::MavenEffectiveDocument *>
> kompose::MavenDocumentPool::GetDependencies(
    const MavenEffectiveDocument &self,
    uint8_t scopes) const
{
    std::unordered_set<const MavenEffectiveDocument *> dependencies;

    for (const auto &dependency : self.Dependencies)
        if (dependency.Scope.value_or(MavenDependencyScope::Compile) & scopes)
        {
            MavenCoordinate dependency_coordinate;
            if (auto res = GetCoordinate(self, dependency) >> dependency_coordinate; !res)
                return res;

            const MavenEffectiveDocument *document;
            if (auto res = GetEffectiveDocument(dependency_coordinate) >> document; !res)
                return res;

            if (document)
                dependencies.insert(document);
        }

    return dependencies;
}

toolkit::result<std::optional<kompose::MavenCoordinate>> kompose::MavenDocumentPool::FindManagedDependency(
    const MavenEffectiveDocument &self,
    const MavenDocumentDependency &dependency) const
{
    MavenCoordinate dependency_coordinate;
    if (auto res = GetCoordinate(self, dependency, true) >> dependency_coordinate; !res)
        return res;

    for (const auto &managed : self.DependencyManagement)
    {
        if (managed.Scope == MavenDependencyScope::Import)
            continue;

        MavenCoordinate managed_coordinate;
        if (auto res = GetCoordinate(self, managed) >> managed_coordinate; !res)
            return res;

        if (managed_coordinate.Group != dependency_coordinate.Group)
            continue;
        if (managed_coordinate.Artifact != dependency_coordinate.Artifact)
            continue;
        if (managed_coordinate.Classifier != dependency_coordinate.Classifier)
            continue;

        return std::optional(std::move(managed_coordinate));
    }

    for (const auto &managed : self.DependencyManagement)
    {
        if (managed.Scope != MavenDependencyScope::Import)
            continue;

        if (managed.Type.value_or("jar") != "pom")
            continue;

        MavenCoordinate bom_coordinate;
        if (auto res = GetCoordinate(self, managed) >> bom_coordinate; !res)
            return res;

        const MavenEffectiveDocument *bom;
        if (auto res = GetEffectiveDocument(bom_coordinate) >> bom; !res)
            return res;

        if (!bom)
            continue;

        std::optional<MavenCoordinate> result;
        if (auto res = FindManagedDependency(*bom, dependency) >> result; !res)
            return res;

        if (result)
            return result;
    }

    const MavenEffectiveDocument *parent;
    if (auto res = GetParent(self) >> parent; !res)
        return res;

    if (parent)
        return FindManagedDependency(*parent, dependency);

    return std::optional<MavenCoordinate>();
}

bool kompose::MatchesProfileConditions(
    const MavenDocumentProfile &profile,
    const MavenProfileActivationContext &context,
    const bool with_default)
{
    for (const auto &by : profile.Activation.By)
    {
        struct
        {
            bool operator()(const MavenDocumentProfileActivationByDefault &by) const
            {
                return with_default && by.Value;
            }

            bool operator()(const MavenDocumentProfileActivationByJdk &by) const
            {
                // TODO: negation
                // TODO: version range
                return with_default || by.Value == context.JdkVersion;
            }

            bool operator()(const MavenDocumentProfileActivationByOs &by) const
            {
                if (with_default)
                    return true;

                // TODO: negation
                if (by.Name && !context.OsName.contains(*by.Name))
                    return false;
                // TODO: negation
                if (by.Family && !context.OsFamily.contains(*by.Family))
                    return false;
                // TODO: negation
                if (by.Arch && !context.OsArch.contains(*by.Arch))
                    return false;
                // TODO: negation
                if (by.Version && !context.OsVersion.contains(*by.Version))
                    return false;

                return true;
            }

            bool operator()(const MavenDocumentProfileActivationByProperty &by) const
            {
                if (with_default)
                    return true;

                if (!by.Value)
                {
                    const auto negate = by.Name.starts_with('!');
                    const auto name = negate ? by.Name.substr(1) : by.Name;

                    const auto defined = context.Properties.contains(name);

                    return negate ? !defined : defined;
                }

                const auto negate = by.Value->starts_with('!');
                const auto value = negate ? by.Value->substr(1) : *by.Value;

                const auto it = context.Properties.find(by.Name);
                if (it == context.Properties.end())
                    return negate;

                const auto &property = it->second;

                return negate ? value != property : value == property;
            }

            bool operator()(const MavenDocumentProfileActivationByFile &by) const
            {
                if (with_default)
                    return true;

                if (by.Exists && by.Missing)
                    return false;

                if (!by.Exists && !by.Missing)
                    return false;

                std::string name;
                bool negate{};

                if (by.Exists)
                {
                    name = *by.Exists;
                    negate = false;
                }
                if (by.Missing)
                {
                    name = *by.Missing;
                    negate = true;
                }

                // TODO: interpolation
                const auto exists = std::filesystem::exists(context.BaseDirectory / name);

                return negate ? !exists : exists;
            }

            const MavenProfileActivationContext &context;
            const bool &with_default;
        }
        visitor
        {
            .context      = context,
            .with_default = with_default,
        };

        if (!std::visit(visitor, by))
            return false;
    }

    return true;
}

std::vector<const kompose::MavenDocumentProfile *> kompose::GetActiveProfiles(
    const MavenDocument &document,
    const MavenProfileActivationContext &context)
{
    std::vector<const MavenDocumentProfile *> profiles;
    bool no_check_default{};

    for (const auto &profile : document.Profiles)
    {
        if (context.InactiveProfiles.contains(profile.Id))
            continue;

        const auto explicitlyActive = context.ActiveProfiles.contains(profile.Id);
        const bool implicitlyActive = MatchesProfileConditions(profile, context, false);

        if (explicitlyActive || implicitlyActive)
        {
            profiles.push_back(&profile);
            no_check_default = true;
        }
    }

    if (!no_check_default)
    {
        for (const auto &profile : document.Profiles)
        {
            if (context.InactiveProfiles.contains(profile.Id))
                continue;

            const bool explicitlyActive = context.ActiveProfiles.contains(profile.Id);
            const bool implicitlyActive = MatchesProfileConditions(profile, context, true);

            if (explicitlyActive || implicitlyActive)
                profiles.push_back(&profile);
        }
    }

    return profiles;
}

toolkit::result<kompose::MavenEffectiveDocument> kompose::BuildEffectiveDocument(
    const MavenDocument &document,
    const MavenProfileActivationContext &context)
{
    const auto profiles = GetActiveProfiles(document, context);

    MavenEffectiveDocument effective
    {
        .Group                = document.Group,
        .Artifact             = document.Artifact,
        .Version              = document.Version,
        .Packaging            = document.Packaging,
        .Modules              = document.Modules,
        .Parent               = document.Parent,
        .DependencyManagement = document.DependencyManagement,
        .Dependencies         = document.Dependencies,
        .Properties           = document.Properties,
    };

    for (const auto *profile : profiles)
    {
        effective.Modules.insert(
            effective.Modules.end(),
            profile->Modules.begin(),
            profile->Modules.end());
        effective.DependencyManagement.insert(
            effective.DependencyManagement.end(),
            profile->DependencyManagement.begin(),
            profile->DependencyManagement.end());
        effective.Dependencies.insert(
            effective.Dependencies.end(),
            profile->Dependencies.begin(),
            profile->Dependencies.end());

        for (const auto &[key, value] : profile->Properties)
            effective.Properties.insert_or_assign(key, value);
    }

    return effective;
}

toolkit::result<std::unordered_set<std::filesystem::path>> kompose::resolve(
    const Project &project,
    const http::client &client,
    const MavenResolveScope scope,
    const std::unordered_set<MavenCoordinate> &coordinates,
    const bool with_sources,
    const std::function<void (std::size_t, std::size_t)> &progress)
{
    std::unordered_set<MavenCoordinate> tree;
    if (auto res = resolve_tree(
                       project,
                       client,
                       scope,
                       coordinates,
                       progress
                   ) >> tree; !res)
        return res;

    std::unordered_set<std::filesystem::path> paths;

    if (progress)
        progress(paths.size(), tree.size());

    bool resolved;
    std::filesystem::path local_path;

    std::unordered_set<MavenCoordinate> missing;

    for (const auto &coordinate : tree)
    {
        auto packaging = coordinate.Packaging;

        if (packaging != "pom")
        {
            if (auto res = coordinate.resolve_file(
                               project,
                               client,
                               true,
                               packaging,
                               &resolved
                           ) >> local_path; !res)
                return res;

            if (resolved)
                paths.insert(local_path);
            else
            {
                if (auto res = coordinate.resolve_file(
                                   project,
                                   client,
                                   true,
                                   "jar",
                                   &resolved
                               ) >> local_path; !res)
                    return res;

                if (resolved)
                    paths.insert(local_path);
                else
                    missing.insert(coordinate);
            }
        }

        if (with_sources)
        {
            if (auto res = coordinate.resolve_file_ex(
                               project,
                               client,
                               "sources",
                               "jar",
                               &resolved
                           ) >> local_path; !res)
                return res;
        }

        if (progress)
            progress(paths.size(), tree.size());
    }

    if (missing.empty())
        return paths;

    std::string missing_string;
    for (auto it = missing.begin(); it != missing.end(); ++it)
    {
        if (it != missing.begin())
            missing_string += ", ";

        missing_string += "'" + it->format() + "'";
    }

    return toolkit::make_error("failed to resolve {}", missing_string);
}

namespace
{
    [[nodiscard]] toolkit::result<> resolve_documents(
        const kompose::Project &project,
        const http::client &client,
        const std::uint8_t scopes,
        const std::unordered_set<kompose::MavenCoordinate> &coordinates,
        const std::function<void (std::size_t, std::size_t)> &progress,
        const kompose::MavenProfileActivationContext &context,
        const int iteration,
        kompose::MavenDocumentPool &pool,
        std::queue<kompose::MavenCoordinate> &queue,
        std::unordered_set<std::string> &visited,
        std::size_t &progress_count)
    {
        if (progress)
            progress(progress_count, coordinates.size());

        for (; !queue.empty(); queue.pop())
        {
            const auto &coordinate = queue.front();

            const auto key = std::format(
                "{}:{}:{}",
                coordinate.Group,
                coordinate.Artifact,
                coordinate.Version);

            if (!visited.insert(key).second)
                continue;

            kompose::MavenDocument document;
            if (auto res = coordinate.resolve_pom(project, client) >> document; !res)
                return res;

            if (progress && coordinates.contains(coordinate))
                progress(++progress_count, coordinates.size());

            pool.Documents.push_back(std::move(document));

            const auto &loaded = pool.Documents.back();

            const kompose::MavenEffectiveDocument *effective;
            if (auto res = pool.GetEffectiveDocument(loaded, context) >> effective; !res)
                return res;

            if (!effective)
                return toolkit::make_error("error");

            if (iteration >= 0 && effective->Parent)
            {
                kompose::MavenCoordinate parent_coordinate;
                if (auto res = pool.GetCoordinate(*effective, *effective->Parent) >> parent_coordinate; !res)
                    return res;

                queue.push(std::move(parent_coordinate));
            }

            if (iteration >= 1)
            {
                for (const auto &dependency : effective->DependencyManagement)
                {
                    if (dependency.Scope != kompose::MavenDependencyScope::Import)
                        continue;

                    if (dependency.Type.value_or("jar") != "pom")
                        continue;

                    kompose::MavenCoordinate dependency_coordinate;
                    if (auto res = pool.GetCoordinate(*effective, dependency) >> dependency_coordinate; !res)
                        return res;

                    queue.push(std::move(dependency_coordinate));
                }
            }

            if (iteration >= 2)
            {
                for (const auto &dependency : effective->Dependencies)
                {
                    if (dependency.Optional.value_or(false))
                        continue;

                    if (!(dependency.Scope.value_or(kompose::MavenDependencyScope::Compile) & scopes))
                        continue;

                    kompose::MavenCoordinate dependency_coordinate;
                    if (auto res = pool.GetCoordinate(*effective, dependency) >> dependency_coordinate; !res)
                        return res;

                    queue.push(std::move(dependency_coordinate));
                }
            }
        }

        return {};
    }
}

toolkit::result<std::unordered_set<kompose::MavenCoordinate>> kompose::resolve_tree(
    const Project &project,
    const http::client &client,
    MavenResolveScope scope,
    const std::unordered_set<MavenCoordinate> &coordinates,
    const std::function<void (std::size_t, std::size_t)> &progress)
{
    if (coordinates.empty())
        return {};

    uint8_t scopes;
    switch (scope)
    {
    case MavenResolveScope::All:
        scopes = 0
                 | MavenDependencyScope::Compile
                 | MavenDependencyScope::Provided
                 | MavenDependencyScope::Runtime;
        break;

    case MavenResolveScope::Common:
        scopes = 0
                 | MavenDependencyScope::Compile
                 | MavenDependencyScope::Runtime;
        break;

    case MavenResolveScope::OnlyCommon:
        scopes = 0
                 | MavenDependencyScope::Compile;
        break;

    case MavenResolveScope::Compile:
        scopes = 0
                 | MavenDependencyScope::Compile
                 | MavenDependencyScope::Provided;
        break;

    case MavenResolveScope::OnlyCompile:
        scopes = 0
                 | MavenDependencyScope::Provided;
        break;

    case MavenResolveScope::Runtime:
        scopes = 0
                 | MavenDependencyScope::Compile
                 | MavenDependencyScope::Runtime;
        break;

    case MavenResolveScope::OnlyRuntime:
        scopes = 0
                 | MavenDependencyScope::Runtime;
        break;
    }

    const auto os_name = toolkit::split(JAVA_OS_NAME, ',');
    const auto os_family = toolkit::split(JAVA_OS_FAMILY, ',');
    const auto os_arch = toolkit::split(JAVA_OS_ARCH, ',');
    const auto os_version = toolkit::split(JAVA_OS_VERSION, ',');

    const MavenProfileActivationContext context
    {
        .OsName           = { os_name.begin(), os_name.end() },
        .OsFamily         = { os_family.begin(), os_family.end() },
        .OsArch           = { os_arch.begin(), os_arch.end() },
        .OsVersion        = { os_version.begin(), os_version.end() },
        .JdkVersion       = "TODO",
        .BaseDirectory    = "TODO",
        .Properties       = {},
        .ActiveProfiles   = {},
        .InactiveProfiles = {},
    };

    MavenDocumentPool pool;
    {
        std::queue<MavenCoordinate> queue;
        std::unordered_set<std::string> visited;
        std::size_t progress_count{};

        for (const auto &coordinate : coordinates)
            queue.push(coordinate);

        if (auto res = resolve_documents(
            project,
            client,
            scopes,
            coordinates,
            progress,
            context,
            0,
            pool,
            queue,
            visited,
            progress_count
        ); !res)
            return res;

        for (const auto &document : pool.EffectiveDocuments)
        {
            for (const auto &dependency : document.DependencyManagement)
            {
                if (dependency.Scope != MavenDependencyScope::Import)
                    continue;

                if (dependency.Type.value_or("jar") != "pom")
                    continue;

                MavenCoordinate dependency_coordinate;
                if (auto res = pool.GetCoordinate(document, dependency) >> dependency_coordinate; !res)
                    return res;

                queue.push(std::move(dependency_coordinate));
            }
        }

        if (auto res = resolve_documents(
            project,
            client,
            scopes,
            coordinates,
            progress,
            context,
            1,
            pool,
            queue,
            visited,
            progress_count
        ); !res)
            return res;

        for (const auto &document : pool.EffectiveDocuments)
        {
            for (const auto &dependency : document.Dependencies)
            {
                if (dependency.Optional.value_or(false))
                    continue;

                if (!(dependency.Scope.value_or(MavenDependencyScope::Compile) & scopes))
                    continue;

                MavenCoordinate dependency_coordinate;
                if (auto res = pool.GetCoordinate(document, dependency) >> dependency_coordinate; !res)
                    return res;

                queue.push(std::move(dependency_coordinate));
            }
        }

        if (auto res = resolve_documents(
            project,
            client,
            scopes,
            coordinates,
            progress,
            context,
            2,
            pool,
            queue,
            visited,
            progress_count
        ); !res)
            return res;
    }

    if (pool.EffectiveDocuments.empty())
        return toolkit::make_error("failed to resolve maven pom documents.");

    std::unordered_set<MavenCoordinate> tree;
    {
        std::unordered_set<std::string> visited;

        std::queue<const MavenEffectiveDocument *> queue;
        for (const auto &coordinate : coordinates)
        {
            const MavenEffectiveDocument *document;
            if (auto res = pool.GetEffectiveDocument(coordinate) >> document; !res)
                return res;

            queue.push(document);
        }

        for (; !queue.empty(); queue.pop())
        {
            const auto *document = queue.front();

            MavenCoordinate coordinate;
            if (auto res = pool.GetCoordinate(*document) >> coordinate; !res)
                return res;

            const auto key = std::format(
                "{}:{}",
                coordinate.Group,
                coordinate.Artifact);

            if (!visited.insert(key).second)
                continue;

            bool any = false;
            for (const auto &source : coordinates)
                if (source.Group == coordinate.Group
                    && source.Artifact == coordinate.Artifact
                    && source.Version == coordinate.Version)
                {
                    coordinate.Classifier = source.Classifier;
                    coordinate.Packaging = source.Packaging;
                    tree.insert(coordinate);
                    any = true;
                }
            if (!any)
                tree.insert(coordinate);

            std::unordered_set<const MavenEffectiveDocument *> dependencies;
            if (auto res = pool.GetDependencies(*document, scopes) >> dependencies; !res)
                return res;

            for (const auto *dependency : dependencies)
                queue.push(dependency);
        }
    }

    return tree;
}

bool data::serializer<xml::node, kompose::MavenDocument>::from_data(
    const xml::node &node,
    kompose::MavenDocument &value)
{
    if (!node.is<xml::element>())
        return false;

    return node.get<xml::element>() >> value;
}

bool data::serializer<xml::element, kompose::MavenDocument>::from_data(
    const xml::element &element,
    kompose::MavenDocument &value)
{
    if (element.tag != "project")
        return false;

    if (const auto *group_element = element.find("groupId"))
        value.Group = group_element->get_text();

    if (const auto *artifact_element = element.find("artifactId"))
        value.Artifact = artifact_element->get_text();

    if (const auto *version_element = element.find("version"))
        value.Version = version_element->get_text();

    if (const auto *packaging_element = element.find("packaging"))
        value.Packaging = packaging_element->get_text();

    if (const auto *modules_element = element.find("modules"))
        for (const auto *module_element : modules_element->find_all("module"))
            value.Modules.push_back(module_element->get_text());

    if (const auto *parent_element = element.find("parent"))
    {
        kompose::MavenDocumentParent parent;
        if (!(*parent_element >> parent))
            return false;
        value.Parent = std::move(parent);
    }

    if (const auto *dependency_management_element = element.find("dependencyManagement"))
        if (const auto *dependencies_element = dependency_management_element->find("dependencies"))
            for (const auto *dependency_element : dependencies_element->find_all("dependency"))
            {
                kompose::MavenDocumentDependency dependency;
                if (!(*dependency_element >> dependency))
                    return false;
                value.DependencyManagement.push_back(std::move(dependency));
            }

    if (const auto *dependencies_element = element.find("dependencies"))
        for (const auto *dependency_element : dependencies_element->find_all("dependency"))
        {
            kompose::MavenDocumentDependency dependency;
            if (!(*dependency_element >> dependency))
                return false;
            value.Dependencies.push_back(std::move(dependency));
        }

    if (const auto *profiles_element = element.find("profiles"))
        for (const auto *profile_element : profiles_element->find_all("profile"))
        {
            kompose::MavenDocumentProfile profile;
            if (!(*profile_element >> profile))
                return false;
            value.Profiles.push_back(std::move(profile));
        }

    if (const auto *properties_element = element.find("properties"))
        for (const auto *property_element : properties_element->elements)
            value.Properties[property_element->tag] = property_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentParent>::from_data(
    const xml::element &element,
    kompose::MavenDocumentParent &value)
{
    if (element.tag != "parent")
        return false;

    const auto *group_element = element.find("groupId");
    const auto *artifact_element = element.find("artifactId");
    const auto *version_element = element.find("version");

    if (!group_element || !artifact_element || !version_element)
        return false;

    value.Group = group_element->get_text();
    value.Artifact = artifact_element->get_text();
    value.Version = version_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentDependency>::from_data(
    const xml::element &element,
    kompose::MavenDocumentDependency &value)
{
    if (element.tag != "dependency")
        return false;

    const auto *group_element = element.find("groupId");
    const auto *artifact_element = element.find("artifactId");

    if (!group_element || !artifact_element)
        return false;

    value.Group = group_element->get_text();
    value.Artifact = artifact_element->get_text();

    if (const auto *version_element = element.find("version"))
        value.Version = version_element->get_text();
    if (const auto *classifier_element = element.find("classifier"))
        value.Classifier = classifier_element->get_text();
    if (const auto *type_element = element.find("type"))
        value.Type = type_element->get_text();
    if (const auto *scope_element = element.find("scope"))
    {
        kompose::MavenDependencyScope scope;
        if (!(*scope_element >> scope))
            return false;
        value.Scope = scope;
    }
    if (const auto *system_path_element = element.find("systemPath"))
        value.SystemPath = system_path_element->get_text();
    if (const auto *optional_element = element.find("optional"))
        value.Optional = optional_element->get_text() == "true";

    if (const auto *exclusions_element = element.find("exclusions"))
        for (const auto *exclusion_element : exclusions_element->find_all("exclusion"))
        {
            kompose::MavenDocumentDependencyExclusion exclusion;
            if (!(*exclusion_element >> exclusion))
                return false;
            value.Exclusions.push_back(std::move(exclusion));
        }

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentDependencyExclusion>::from_data(
    const xml::element &element,
    kompose::MavenDocumentDependencyExclusion &value)
{
    if (element.tag != "exclusion")
        return false;

    if (const auto *group_element = element.find("groupId"))
        value.Group = group_element->get_text();

    if (const auto *artifact_element = element.find("artifactId"))
        value.Artifact = artifact_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDependencyScope>::from_data(
    const xml::element &element,
    kompose::MavenDependencyScope &value)
{
    static const std::unordered_map<std::string_view, kompose::MavenDependencyScope> map
    {
        { "compile", kompose::MavenDependencyScope::Compile },
        { "provided", kompose::MavenDependencyScope::Provided },
        { "runtime", kompose::MavenDependencyScope::Runtime },
        { "test", kompose::MavenDependencyScope::Test },
        { "system", kompose::MavenDependencyScope::System },
        { "import", kompose::MavenDependencyScope::Import },
    };

    if (element.tag != "scope")
        return false;

    const auto text = element.get_text();

    if (const auto it = map.find(text); it != map.end())
    {
        value = it->second;
        return true;
    }

    return false;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfile>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfile &value)
{
    if (element.tag != "profile")
        return false;

    if (const auto *id_element = element.find("id"))
        value.Id = id_element->get_text();

    if (const auto *activation_element = element.find("activation"))
        if (!(*activation_element >> value.Activation))
            return false;

    if (const auto *modules_element = element.find("modules"))
        for (const auto *module_element : modules_element->find_all("module"))
            value.Modules.push_back(module_element->get_text());

    if (const auto *dependency_management_element = element.find("dependencyManagement"))
        if (const auto *dependencies_element = dependency_management_element->find("dependencies"))
            for (const auto *dependency_element : dependencies_element->find_all("dependency"))
            {
                kompose::MavenDocumentDependency dependency;
                if (!(*dependency_element >> dependency))
                    return false;
                value.DependencyManagement.push_back(std::move(dependency));
            }

    if (const auto *dependencies_element = element.find("dependencies"))
        for (const auto *dependency_element : dependencies_element->find_all("dependency"))
        {
            kompose::MavenDocumentDependency dependency;
            if (!(*dependency_element >> dependency))
                return false;
            value.Dependencies.push_back(std::move(dependency));
        }

    if (const auto *properties_element = element.find("properties"))
        for (const auto *property_element : properties_element->elements)
            value.Properties[property_element->tag] = property_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivation>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivation &value)
{
    if (element.tag != "activation")
        return false;

    for (const auto *default_element : element.find_all("activeByDefault"))
    {
        kompose::MavenDocumentProfileActivationByDefault by;
        if (!(*default_element >> by))
            return false;
        value.By.emplace_back(by);
    }

    for (const auto *jdk_element : element.find_all("jdk"))
    {
        kompose::MavenDocumentProfileActivationByJdk by;
        if (!(*jdk_element >> by))
            return false;
        value.By.emplace_back(std::move(by));
    }

    for (const auto *os_element : element.find_all("os"))
    {
        kompose::MavenDocumentProfileActivationByOs by;
        if (!(*os_element >> by))
            return false;
        value.By.emplace_back(std::move(by));
    }

    for (const auto *property_element : element.find_all("property"))
    {
        kompose::MavenDocumentProfileActivationByProperty by;
        if (!(*property_element >> by))
            return false;
        value.By.emplace_back(std::move(by));
    }

    for (const auto *file_element : element.find_all("file"))
    {
        kompose::MavenDocumentProfileActivationByFile by;
        if (!(*file_element >> by))
            return false;
        value.By.emplace_back(std::move(by));
    }

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivationByDefault>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivationByDefault &value)
{
    if (element.tag != "activeByDefault")
        return false;

    value.Value = element.get_text() == "true";
    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivationByJdk>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivationByJdk &value)
{
    if (element.tag != "jdk")
        return false;

    value.Value = element.get_text();
    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivationByOs>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivationByOs &value)
{
    if (element.tag != "os")
        return false;

    if (const auto *name_element = element.find("name"))
        value.Name = name_element->get_text();

    if (const auto *family_element = element.find("family"))
        value.Family = family_element->get_text();

    if (const auto *arch_element = element.find("arch"))
        value.Arch = arch_element->get_text();

    if (const auto *version_element = element.find("version"))
        value.Version = version_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivationByProperty>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivationByProperty &value)
{
    if (element.tag != "property")
        return false;

    if (const auto *name_element = element.find("name"))
        value.Name = name_element->get_text();

    if (const auto *value_element = element.find("value"))
        value.Value = value_element->get_text();

    return true;
}

bool data::serializer<xml::element, kompose::MavenDocumentProfileActivationByFile>::from_data(
    const xml::element &element,
    kompose::MavenDocumentProfileActivationByFile &value)
{
    if (element.tag != "file")
        return false;

    if (const auto *exists_element = element.find("exists"))
        value.Exists = exists_element->get_text();

    if (const auto *missing_element = element.find("missing"))
        value.Missing = missing_element->get_text();

    return true;
}
