#include <maven.hxx>
#include <project.hxx>

#include <xml/xml.hxx>

#include <http/client.hxx>
#include <http/http.hxx>

#include <toolkit/string.hxx>

#include <fstream>
#include <queue>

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

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocument::GetCoordinate(const MavenDocumentPool &pool) const
{
    std::string group, artifact, version;

    if (Group)
        group = *Group;
    else if (Parent)
        group = Parent->Group;
    else
        return toolkit::make_error("missing maven document group");

    if (Artifact)
        artifact = *Artifact;
    else if (Parent)
        artifact = Parent->Artifact;
    else
        return toolkit::make_error("missing maven document artifact");

    if (Version)
        version = *Version;
    else if (Parent)
        version = Parent->Version;
    else
        return toolkit::make_error("missing maven document version");

    if (group.starts_with("${") && group.ends_with('}'))
    {
        const auto key = group.substr(2, group.length() - 3);

        if (auto res = GetProperty(pool, key) >> group; !res)
            return res;
    }

    if (artifact.starts_with("${") && artifact.ends_with('}'))
    {
        const auto key = artifact.substr(2, artifact.length() - 3);

        if (auto res = GetProperty(pool, key) >> artifact; !res)
            return res;
    }

    if (version.starts_with("${") && version.ends_with('}'))
    {
        const auto key = version.substr(2, version.length() - 3);

        if (auto res = GetProperty(pool, key) >> version; !res)
            return res;
    }

    return MavenCoordinate
    {
        .Group     = std::move(group),
        .Artifact  = std::move(artifact),
        .Version   = std::move(version),
        .Packaging = Packaging,
    };
}

toolkit::result<std::string> kompose::MavenDocument::GetProperty(
    const MavenDocumentPool &pool,
    const std::string &key) const
{
    if (const auto it = Properties.find(key); it != Properties.end())
        return it->second;

    const MavenDocument *parent;
    if (auto res = GetParent(pool) >> parent; !res)
        return res;

    if (parent)
        return parent->GetProperty(pool, key);

    return toolkit::make_error("undefined property '{}'", key);
}

toolkit::result<const kompose::MavenDocument *> kompose::MavenDocument::GetParent(const MavenDocumentPool &pool) const
{
    if (!Parent)
        return nullptr;

    for (const auto &document : pool.Documents)
    {
        MavenCoordinate document_coordinate;
        if (auto res = document.GetCoordinate(pool) >> document_coordinate; !res)
            return res;

        if (document_coordinate.Group != Parent->Group)
            continue;
        if (document_coordinate.Artifact != Parent->Artifact)
            continue;
        if (document_coordinate.Version != Parent->Version)
            continue;

        return &document;
    }

    return nullptr;
}

toolkit::result<std::unordered_set<const kompose::MavenDocument *>> kompose::MavenDocument::GetDependencies(
    const MavenDocumentPool &pool,
    const uint8_t scopes) const
{
    std::unordered_set<const MavenDocument *> dependencies;

    for (const auto &dependency : Dependencies)
        if (dependency.Scope.value_or(MavenDependencyScope::Compile) & scopes)
        {
            MavenCoordinate dependency_coordinate;
            if (auto res = pool.GetCoordinate(*this, dependency) >> dependency_coordinate; !res)
                return res;

            for (const auto &document : pool.Documents)
            {
                MavenCoordinate document_coordinate;
                if (auto res = document.GetCoordinate(pool) >> document_coordinate; !res)
                    return res;

                if (document_coordinate.Group != dependency_coordinate.Group)
                    continue;
                if (document_coordinate.Artifact != dependency_coordinate.Artifact)
                    continue;
                if (document_coordinate.Version != dependency_coordinate.Version)
                    continue;

                dependencies.insert(&document);
                break;
            }
        }

    return dependencies;
}

toolkit::result<std::unordered_set<const kompose::MavenDocument *>> kompose::MavenDocument::GetDependencies(
    const MavenDocumentPool &pool,
    MavenDependencyScope scope) const
{
    return GetDependencies(pool, static_cast<uint8_t>(scope));
}

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocumentPool::GetCoordinate(
    const MavenDocument &document,
    const MavenDocumentParent &parent) const
{
    auto group = parent.Group;
    auto artifact = parent.Artifact;
    auto version = parent.Version;

    if (group.starts_with("${") && group.ends_with('}'))
    {
        auto key = group.substr(2, group.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            group = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    if (artifact.starts_with("${") && artifact.ends_with('}'))
    {
        auto key = artifact.substr(2, artifact.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            artifact = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    if (version.starts_with("${") && version.ends_with('}'))
    {
        auto key = version.substr(2, version.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            version = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    return MavenCoordinate
    {
        .Group    = std::move(group),
        .Artifact = std::move(artifact),
        .Version  = std::move(version),
    };
}

toolkit::result<kompose::MavenCoordinate> kompose::MavenDocumentPool::GetCoordinate(
    const MavenDocument &document,
    const MavenDocumentDependency &dependency) const
{
    auto group = dependency.Group;
    auto artifact = dependency.Artifact;

    std::string version;
    if (dependency.Version)
        version = *dependency.Version;
    else if (document.Parent)
        version = document.Parent->Version;
    else
        return toolkit::make_error("missing maven document version");

    auto classifier = dependency.Classifier;

    if (group.starts_with("${") && group.ends_with('}'))
    {
        auto key = group.substr(2, group.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            group = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    if (artifact.starts_with("${") && artifact.ends_with('}'))
    {
        auto key = artifact.substr(2, artifact.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            artifact = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    if (version.starts_with("${") && version.ends_with('}'))
    {
        auto key = version.substr(2, version.length() - 3);

        if (auto value = document.GetProperty(*this, key))
            version = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    if (classifier && classifier->starts_with("${") && classifier->ends_with('}'))
    {
        auto key = classifier->substr(2, classifier->length() - 3);

        if (auto value = document.GetProperty(*this, key))
            classifier = std::move(*value);
        else
            return toolkit::make_error("missing maven document property '{}'", key);
    }

    return MavenCoordinate
    {
        .Group      = std::move(group),
        .Artifact   = std::move(artifact),
        .Version    = std::move(version),
        .Classifier = std::move(classifier),
    };
}

toolkit::result<const kompose::MavenDocument *> kompose::MavenDocumentPool::GetDocument(
    const MavenCoordinate &coordinate) const
{
    for (const auto &document : Documents)
    {
        MavenCoordinate document_coordinate;
        if (auto res = document.GetCoordinate(*this) >> document_coordinate; !res)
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

    MavenDocumentPool pool;
    {
        std::unordered_set<std::string> visited;

        std::queue<MavenCoordinate> queue;
        for (const auto &coordinate : coordinates)
            queue.push(coordinate);

        std::size_t i = 0;
        for (; !queue.empty(); queue.pop())
        {
            const auto &coordinate = queue.front();

            if (!visited.insert(
                std::format("{}:{}:{}", coordinate.Group, coordinate.Artifact, coordinate.Version)).second)
                continue;

            MavenDocument document;
            if (auto res = coordinate.resolve_pom(project, client) >> document; !res)
                return res;

            if (progress && coordinates.contains(coordinate))
                progress(++i, coordinates.size());

            pool.Documents.push_back(std::move(document));

            const auto &ref = pool.Documents.back();

            if (ref.Parent)
            {
                MavenCoordinate c;
                if (auto res = pool.GetCoordinate(ref, *ref.Parent) >> c; !res)
                    return res;

                queue.push(std::move(c));
            }

            for (const auto &dependency : ref.Dependencies)
            {
                if (dependency.Optional.value_or(false))
                    continue;

                if (!(dependency.Scope.value_or(MavenDependencyScope::Compile) & scopes))
                    continue;

                MavenCoordinate c;
                if (auto res = pool.GetCoordinate(ref, dependency) >> c; !res)
                    return res;

                queue.push(std::move(c));
            }
        }
    }

    if (pool.Documents.empty())
        return toolkit::make_error("failed to resolve maven pom documents.");

    std::unordered_set<MavenCoordinate> tree;
    {
        std::unordered_set<std::string> visited;

        std::queue<const MavenDocument *> queue;
        for (const auto &coordinate : coordinates)
        {
            const MavenDocument *document;
            if (auto res = pool.GetDocument(coordinate) >> document; !res)
                return res;

            queue.push(document);
        }

        for (; !queue.empty(); queue.pop())
        {
            const auto *document = queue.front();

            MavenCoordinate coordinate;
            if (auto res = document->GetCoordinate(pool) >> coordinate; !res)
                return res;

            if (!visited.insert(std::format("{}:{}", coordinate.Group, coordinate.Artifact)).second)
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

            std::unordered_set<const MavenDocument *> dependencies;
            if (auto res = document->GetDependencies(pool, scopes) >> dependencies; !res)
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

    const auto *group_element = element.find("groupId");
    const auto *artifact_element = element.find("artifactId");

    if (!group_element || !artifact_element)
        return false;

    value.Group = group_element->get_text();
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
