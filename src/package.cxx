#include <kompose.hxx>
#include <process.hxx>

#include <toolkit/string.hxx>

#include <fstream>
#include <iostream>
#include <queue>

[[nodiscard]] static toolkit::result<> create_directory(const std::filesystem::path &path)
{
    if (std::error_code ec; std::filesystem::create_directories(path, ec), ec)
        return toolkit::make_error(
            "failed to create directory '{}': {} ({})",
            path.string(),
            ec.message(),
            ec.value());

    return {};
}

[[nodiscard]] static toolkit::result<> remove_directory(const std::filesystem::path &path)
{
    if (std::error_code ec; std::filesystem::remove_all(path, ec), ec)
        return toolkit::make_error(
            "failed to remove directory '{}': {} ({})",
            path.string(),
            ec.message(),
            ec.value());

    return {};
}

[[nodiscard]] static toolkit::result<> copy_file(
    const std::filesystem::path &from,
    const std::filesystem::path &to,
    const std::filesystem::copy_options options)
{
    if (std::error_code ec; std::filesystem::copy_file(from, to, options, ec), ec)
        return toolkit::make_error(
            "failed to copy file from '{}' to '{}': {} ({})",
            from.string(),
            to.string(),
            ec.message(),
            ec.value());

    return {};
}

[[nodiscard]] static toolkit::result<> remove_file(const std::filesystem::path &path)
{
    if (std::error_code ec; std::filesystem::remove(path, ec), ec)
        return toolkit::make_error(
            "failed to remove file '{}': {} ({})",
            path.string(),
            ec.message(),
            ec.value());

    return {};
}

[[nodiscard]] static bool is_service_descriptor(const std::filesystem::path &path)
{
    const auto key = path.generic_string();
    constexpr std::string_view prefix = "META-INF/services/";

    return key.compare(0, prefix.size(), prefix) == 0 && key.size() > prefix.size();
}

[[nodiscard]] static toolkit::result<> merge_service_descriptors(
    const std::filesystem::path &output,
    const std::vector<std::filesystem::path> &input)
{
    std::unordered_set<std::string> providers;
    std::vector<std::string> lines;

    for (const auto &path : input)
    {
        std::ifstream stream(path, std::ios::binary);

        if (!stream)
            return toolkit::make_error("failed to open input service descriptor '{}'", path.string());

        std::string line;

        while (std::getline(stream, line))
        {
            const auto comment = line.find('#');

            auto provider = toolkit::trim(line.substr(0, comment));

            if (provider.empty())
                continue;

            if (!providers.insert(provider).second)
                continue;

            lines.push_back(std::move(provider));
        }

        if (stream.bad())
            return toolkit::make_error("failed to read input service descriptor '{}'", path.string());
    }

    if (auto res = ::create_directory(output.parent_path()); !res)
        return res;

    std::ofstream stream(output, std::ios::binary | std::ios::trunc);

    if (!stream)
        return toolkit::make_error("failed to open output service descriptor '{}'", output.string());

    for (const auto &line : lines)
        stream << line << '\n';

    if (stream.bad())
        return toolkit::make_error("failed to write output service descriptor '{}'", output.string());

    return {};
}

[[nodiscard]] static toolkit::result<> package_jar(
    const std::filesystem::path &args_file,
    const std::filesystem::path &output_file,
    const std::filesystem::path &fat_directory,
    const std::optional<std::string> &main,
    const std::unordered_set<const kompose::SourceSet *> &source_sets)
{
    std::vector<std::string> args
    {
        "-c",
        "-f",
        output_file,
    };

    if (main)
    {
        args.emplace_back("-e");
        args.push_back(*main);
    }

    std::unordered_map<std::filesystem::path, std::filesystem::path> file_paths;
    std::unordered_map<std::filesystem::path, std::vector<std::filesystem::path>> service_paths;

    auto add_directory = [&file_paths, &service_paths](const std::filesystem::path &directory)
    {
        if (!std::filesystem::exists(directory))
            return;

        for (const auto &entry : std::filesystem::recursive_directory_iterator(directory))
        {
            if (entry.is_directory())
                continue;

            const auto path = std::filesystem::canonical(entry.path());
            const auto key = std::filesystem::relative(path, directory);

            if (key == "META-INF/MANIFEST.MF")
                continue;

            if (is_service_descriptor(key))
            {
                service_paths[key].push_back(path);
                continue;
            }

            if (file_paths.contains(key))
                std::cerr << "duplicate file '" << key.string() << "'" << std::endl;

            file_paths[key] = directory;
        }
    };

    for (const auto *source_set : source_sets)
    {
        add_directory(source_set->Build / "classes");
        add_directory(source_set->Source / "resources");
    }

    add_directory(fat_directory);

    const auto merged_services_directory = args_file.parent_path() / "services";
    if (std::filesystem::exists(merged_services_directory))
        if (auto res = ::remove_directory(merged_services_directory); !res)
            return res;

    for (const auto &[file, input] : service_paths)
    {
        if (auto res = merge_service_descriptors(merged_services_directory / file, input); !res)
            return res;

        file_paths[file] = merged_services_directory;
    }

    for (const auto &[file, directory] : file_paths)
    {
        args.emplace_back("-C");
        args.push_back(directory);
        args.push_back(file);
    }

    {
        std::ofstream stream(args_file, std::ios::binary);

        if (!stream)
            return toolkit::make_error("failed to open args file '{}'", args_file.string());

        for (const auto &arg : args)
            stream << arg << '\n';

        if (stream.bad())
            return toolkit::make_error("failed to write args file '{}'", args_file.string());
    }

    if (auto res = kompose::Process(
        { "jar", std::format("@{}", args_file.string()) }
    )(std::cout, std::cerr); !res)
        return res;

    return {};
}

[[nodiscard]] static toolkit::result<> package_sources_jar(
    const std::filesystem::path &args_file,
    const std::filesystem::path &output_file,
    const std::unordered_set<const kompose::SourceSet *> &source_sets)
{
    std::vector<std::string> args
    {
        "-c",
        "-f",
        output_file,
    };

    std::unordered_map<std::filesystem::path, std::filesystem::path> file_paths;

    auto add_directory = [&file_paths](const std::filesystem::path &directory)
    {
        if (!std::filesystem::exists(directory))
            return;

        for (const auto &entry : std::filesystem::recursive_directory_iterator(directory))
        {
            if (entry.is_directory())
                continue;

            const auto path = std::filesystem::canonical(entry.path());
            const auto key = std::filesystem::relative(path, directory);

            if (file_paths.contains(key))
                std::cerr << "duplicate file '" << key.string() << "'" << std::endl;

            file_paths[key] = directory;
        }
    };

    for (const auto *source_set : source_sets)
        add_directory(source_set->Source / "kotlin");

    for (const auto &[file, directory] : file_paths)
    {
        args.emplace_back("-C");
        args.push_back(directory);
        args.push_back(file);
    }

    {
        std::ofstream stream(args_file, std::ios::binary);

        if (!stream)
            return toolkit::make_error("failed to open args file '{}'", args_file.string());

        for (const auto &arg : args)
            stream << arg << '\n';

        if (stream.bad())
            return toolkit::make_error("failed to write args file '{}'", args_file.string());
    }

    if (auto res = kompose::Process(
        { "jar", std::format("@{}", args_file.string()) }
    )(std::cout, std::cerr); !res)
        return res;

    return {};
}

toolkit::result<> kompose::package(
    const Project &project,
    const Module &module,
    const http::client &client,
    const bool fat)
{
    // only package non-test source sets
    auto source_sets = module.GetSourceSets(false);

    const auto args_file = module.Build / "args";
    const auto output_file = module.Build / module.Artifact.get_filename("jar");
    const auto fat_directory = module.Build / "fat";

    const auto sources_args_file = module.Build / "args-sources";
    const auto sources_output_file = module.Build / module.Artifact.get_filename("sources", "jar");

    bool generate_sources;
    std::optional<std::string> main;

    switch (module.Type)
    {
    case ModuleType::Application:
    {
        const auto &data = std::get<ApplicationModuleData>(module.Data);

        generate_sources = false;
        main = data.Main;

        break;
    }

    case ModuleType::Library:
    {
        const auto &data = std::get<LibraryModuleData>(module.Data);

        generate_sources = data.IncludeSources;

        break;
    }
    }

    if (std::filesystem::exists(fat_directory))
        if (auto res = ::remove_directory(fat_directory); !res)
            return res;

    if (fat)
    {
        if (auto res = ::create_directory(fat_directory); !res)
            return res;

        std::queue<const SourceSet *> queue;
        for (const auto *source_set : source_sets)
            queue.push(source_set);

        for (; !queue.empty(); queue.pop())
        {
            const auto *source_set = queue.front();
            source_sets.insert(source_set);

            for (const auto *dependency : source_set->Compile.Modules)
                for (const auto *set : dependency->GetSourceSets(false))
                    queue.push(set);
            for (const auto *dependency : source_set->Runtime.Modules)
                for (const auto *set : dependency->GetSourceSets(false))
                    queue.push(set);

            for (const auto *include : source_set->Include)
                queue.push(include);
        }

        std::unordered_set<MavenCoordinate> coordinates;
        for (const auto *source_set : source_sets)
        {
            coordinates.insert(source_set->Compile.Maven.begin(), source_set->Compile.Maven.end());
            coordinates.insert(source_set->Runtime.Maven.begin(), source_set->Runtime.Maven.end());
        }

        std::unordered_set<std::filesystem::path> jar_paths;
        if (auto res = resolve(
                           project,
                           client,
                           MavenResolveScope::ResolveAll,
                           coordinates
                       ) >> jar_paths; !res)
            return res;

        const auto extraction_directory = module.Build / "extraction";

        if (std::filesystem::exists(extraction_directory))
            if (auto res = ::remove_directory(extraction_directory); !res)
                return res;

        if (auto res = ::create_directory(extraction_directory); !res)
            return res;

        std::unordered_map<std::filesystem::path, std::vector<std::filesystem::path>> service_paths;

        std::size_t jar_index{};

        for (const auto &path : jar_paths)
        {
            const auto extraction_target = extraction_directory / std::to_string(jar_index++);

            if (auto res = ::create_directory(extraction_target); !res)
                return res;

            if (auto res = Process
            {
                .Args             = { "jar", "-x", "-f", path },
                .WorkingDirectory = extraction_target,
            }(std::cout, std::cerr); !res)
                return res;

            for (const auto &entry : std::filesystem::recursive_directory_iterator(extraction_target))
            {
                if (entry.is_directory())
                    continue;

                const auto &entry_path = entry.path();
                const auto key = std::filesystem::relative(entry_path, extraction_target);

                if (key == "META-INF/MANIFEST.MF")
                    continue;

                if (is_service_descriptor(key))
                {
                    service_paths[key].push_back(entry_path);
                    continue;
                }

                const auto destination = fat_directory / key;

                if (auto res = ::create_directory(destination.parent_path()); !res)
                    return res;

                if (std::filesystem::exists(destination))
                    std::cerr << "duplicate file '" << key.string() << "'" << std::endl;

                if (auto res = ::copy_file(
                    entry_path,
                    destination,
                    std::filesystem::copy_options::overwrite_existing); !res)
                    return res;
            }
        }

        for (const auto &[file, input] : service_paths)
            if (auto res = merge_service_descriptors(fat_directory / file, input); !res)
                return res;

        if (auto res = ::remove_directory(extraction_directory); !res)
            return res;
    }

    if (auto res = package_jar(args_file, output_file, fat_directory, main, source_sets); !res)
        return res;

    if (generate_sources)
        if (auto res = package_sources_jar(sources_args_file, sources_output_file, source_sets); !res)
            return res;

    return {};
}
