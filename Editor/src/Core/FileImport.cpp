// Editor/src/Core/FileImport.cpp

#include "FileImport.h"
#include "FileChanges.h"
#include "Trash.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr size_t MostFiles = 20000;

	static std::string GetName(const std::string& path) { return path.substr(path.rfind('/') + 1); }

	static std::string ToLower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return text;
	}

	static bool IsThere(const std::string& path)
	{
		std::error_code error;
		return fs::exists(fs::symlink_status(Paths::Resolve(path), error));
	}

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	std::string GetProjectPath(const std::string& path)
	{
		std::error_code error;
		const fs::path file = fs::weakly_canonical(Paths::Resolve(path), error);
		const fs::path way = file.lexically_relative(fs::weakly_canonical(Paths::Resolve("assets"), error));
		return way.empty() || *way.begin() == ".." ? "" : Paths::Clean("assets/" + Paths::ToUtf8(way));
	}

	// ----- What belongs to it, and where it goes -----

	// Another system may allow more than ours
	static std::string GetGoodName(std::string name)
	{
		for (char& letter : name)
			if (static_cast<unsigned char>(letter) < 32 || std::string("\\:*?\"<>|").find(letter) != std::string::npos) letter = '_';
		while (!name.empty() && (name.front() == '.' || name.front() == ' ')) name.erase(0, 1);
		while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
		// "WOOD.JPG" is a texture too
		const std::string ending = name.substr(std::min(name.rfind('.'), name.size()));
		if (GetAssetKind(name) == AssetKind::Other && GetAssetKind(ToLower(ending)) != AssetKind::Other)
			name.replace(name.size() - ending.size(), ending.size(), ToLower(ending));
		if (name.size() > 100) name = name.substr(0, 100 - std::min<size_t>(ending.size(), 20)) + ending.substr(0, 20);
		return CheckFileName(name).empty() ? name : "_" + name;
	}

	static std::string GetGoodPath(const std::string& path)
	{
		std::string good;
		for (size_t begin = 0, end = 0; end != std::string::npos; begin = end + 1)
		{
			end = path.find('/', begin);
			good += (good.empty() ? "" : "/") + GetGoodName(path.substr(begin, end - begin));
		}
		return good;
	}

	// The nearest folder above it with this name. So the names inside of its files are right again
	static std::string FindRoot(const std::string& path)
	{
		const size_t place = path.rfind("/assets/");
		return place != std::string::npos ? path.substr(0, place + 7) : "";
	}

	namespace
	{
		class ImportSearch
		{
		public:
			ImportSearch(const ImportRequest& request, const std::atomic<bool>& isStopped) : m_Request(request), m_IsStopped(isStopped) {}

			void AddFile(const std::string& path)
			{
				const AssetKind kind = GetAssetKind(GetGoodName(GetName(path)));
				const std::string root = FindRoot(path);
				const bool namesAssets = kind == AssetKind::Scene || kind == AssetKind::Prefab || kind == AssetKind::Material;
				std::string to = m_Request.Folder + "/" + GetName(path);
				if (namesAssets && !root.empty())
					to = "assets" + path.substr(root.size());  // As in the other project
				else if (kind == AssetKind::Model && m_Request.OwnFolder && !m_Files.GetUses(path).empty())
				{
					// Unless its own folder is the chosen one, from the last import
					const std::string own = "/" + GetName(path).substr(0, GetName(path).rfind('.'));
					to = m_Request.Folder + (m_Request.Folder.ends_with(own) ? "" : own) + "/" + GetName(path);
				}
				Files[Add(path, to, root)].IsDropped = true;
				Follow();
			}

			void AddFolder(const std::string& path)
			{
				std::error_code error;
				std::vector<std::string> files;
				for (fs::recursive_directory_iterator i(Paths::Resolve(path), fs::directory_options::skip_permission_denied, error), end; !error && i != end; i.increment(error))
				{
					std::error_code unknown;
					if (IsOver()) return;
					if (!i->is_regular_file(unknown)) continue;
					files.push_back(Paths::Clean(Paths::ToUtf8(i->path())));
					if (files.size() > MostFiles) break;
				}
				std::sort(files.begin(), files.end());  // Each system has an order of its own
				for (const std::string& file : files) Add(file, m_Request.Folder + file.substr(GetFolder(path).size()), FindRoot(file));
				Follow();
			}

			std::vector<ImportFile> Files;

		private:
			bool IsOver() const { return m_IsStopped || Files.size() > MostFiles; }

			size_t Add(const std::string& from, const std::string& to, const std::string& root)
			{
				const auto [known, isNew] = m_Known.try_emplace(from, Files.size());
				if (!isNew) return known->second;

				const auto place = m_Request.Places.find(from);  // Chapter 72f
				ImportFile file{ from, place != m_Request.Places.end() ? place->second : GetGoodPath(to), root };
				file.IsRenamed = place == m_Request.Places.end() && file.To != to;
				std::error_code error;
				const fs::path source = Paths::Resolve(from);
				if (!fs::is_regular_file(source, error)) file.State = ImportState::Missing;
				else file.Size = fs::file_size(source, error);

				// Two files cannot go to the same place. For Windows, "A" and "a" are the same
				const std::string wanted = file.To;
				const size_t end = wanted.size() - (GetName(wanted).find('.') != std::string::npos ? wanted.size() - wanted.rfind('.') : 0);
				for (int i = 2; m_Taken.contains(ToLower(file.To)) || fs::is_directory(Paths::Resolve(file.To), error); i++)
				{
					file.To = wanted.substr(0, end) + "_" + std::to_string(i) + wanted.substr(end);
					file.IsRenamed = true;
				}
				m_Taken.insert(ToLower(file.To));
				Files.push_back(std::move(file));
				return Files.size() - 1;
			}

			// The list grows while we go through it, as in AssetFiles::Look()
			void Follow()
			{
				for (; m_Next < Files.size() && !IsOver(); m_Next++)
				{
					const ImportFile file = Files[m_Next];
					if (file.State == ImportState::Missing) continue;
					for (const std::string& use : m_Files.GetUses(file.From))
					{
						if (use.starts_with("resources/")) continue;
						std::string from = use, to = use;
						if (use.starts_with("assets/"))
						{
							// Without its project, we can only look if this one has it
							if (file.Root.empty() && IsThere(use)) continue;
							if (!file.Root.empty()) from = file.Root + use.substr(6);
						}
						else if (const std::string folder = GetFolder(file.From) + "/"; use.starts_with(folder))
							to = GetFolder(file.To) + "/" + use.substr(folder.size());
						else
							to = GetFolder(file.To) + "/" + GetName(use);  // Not above the folder of the model
						Files[Add(from, to, file.Root)].IsNeeded = true;
					}
				}
			}

			const ImportRequest& m_Request;
			const std::atomic<bool>& m_IsStopped;
			AssetFiles m_Files;
			std::map<std::string, size_t> m_Known;  // By where it is now
			std::set<std::string> m_Taken;
			size_t m_Next = 0;
		};
	}

	// The names inside of a file have to lead to the new places
	class NewTexts
	{
	public:
		explicit NewTexts(const ImportPlan& plan)
		{
			const std::vector<std::string> targets = plan.GetTargets();
			for (size_t i = 0; i < targets.size(); i++)
			{
				const ImportFile& file = plan.Files[i];
				m_InModels[file.From] = targets[i];
				if (!file.Root.empty() && file.From.starts_with(file.Root + "/")) m_InProjects[file.Root]["assets" + file.From.substr(file.Root.size())] = targets[i];
			}
		}

		std::string Get(const ImportFile& file)
		{
			const std::string text = ReadText(Paths::Resolve(file.From));
			return GetAssetKind(file.To) == AssetKind::Model ? ReplaceNamesInModel(text, file.From, m_InModels, true) : ReplaceNames(text, m_InProjects[file.Root]);
		}

	private:
		NewNames m_InModels;                          // Complete paths
		std::map<std::string, NewNames> m_InProjects; // For each project that files come from
	};

	static bool HasSameContents(const fs::path& a, const fs::path& b)
	{
		std::error_code error;
		if (fs::file_size(a, error) != fs::file_size(b, error) || error) return false;
		std::ifstream first(a, std::ios::binary), second(b, std::ios::binary);
		std::vector<char> one(1 << 16), two(1 << 16);
		while (first && second)
		{
			first.read(one.data(), static_cast<std::streamsize>(one.size()));
			second.read(two.data(), static_cast<std::streamsize>(two.size()));
			if (first.gcount() != second.gcount() || !std::equal(one.begin(), one.begin() + first.gcount(), two.begin())) return false;
		}
		return first.eof() && second.eof();
	}

	std::vector<std::string> ImportPlan::GetTargets() const
	{
		std::vector<std::string> targets;
		std::set<std::string> taken;
		for (const ImportFile& file : Files) taken.insert(ToLower(file.To));
		for (const ImportFile& file : Files)
		{
			std::string target = file.To;
			if (file.State == ImportState::Other && file.Choice == ImportChoice::KeepBoth)
			{
				const size_t end = std::min(target.rfind('.'), target.size());
				for (int i = 2; taken.contains(ToLower(target)) || IsThere(target); i++)
					target = file.To.substr(0, end) + "_" + std::to_string(i) + file.To.substr(end);
				taken.insert(ToLower(target));
			}
			targets.push_back(target);
		}
		return targets;
	}

	size_t ImportPlan::Count(ImportState state) const
	{
		return static_cast<size_t>(std::count_if(Files.begin(), Files.end(), [&](const ImportFile& file) { return file.State == state; }));
	}

	ImportPlan PlanImport(const ImportRequest& request, const std::atomic<bool>& isStopped)
	{
		ImportSearch search(request, isStopped);
		std::vector<std::string> others;
		std::error_code error;
		// Files that need others come first. A texture that the user has dropped together with its model belongs to the model
		for (const std::string& each : request.Paths)
		{
			const std::string path = Paths::Clean(each);
			if (path.empty()) continue;
			if (fs::is_directory(Paths::Resolve(path), error)) search.AddFolder(path);
			else if (HasNames(path)) search.AddFile(path);
			else others.push_back(path);
		}
		for (const std::string& path : others) search.AddFile(path);

		ImportPlan plan;
		if (search.Files.size() > MostFiles)
		{
			plan.Fault = "These are more than " + std::to_string(MostFiles) + " files. Import a smaller folder";
			return plan;
		}
		plan.Files = std::move(search.Files);
		NewTexts texts(plan);
		for (ImportFile& file : plan.Files)
		{
			if (isStopped) return plan;
			if (file.State != ImportState::Missing && IsThere(file.To))
			{
				const fs::path target = Paths::Resolve(file.To);
				const bool isSame = HasNames(file.From) ? texts.Get(file) == ReadText(target) : HasSameContents(Paths::Resolve(file.From), target);
				file.State = isSame ? ImportState::Same : ImportState::Other;
				file.IsUnsaved = !isSame && request.Unsaved.contains(file.To);
			}
			const bool isUseful = file.IsNeeded || GetAssetKind(file.To) != AssetKind::Other;
			if (file.State == ImportState::Missing || file.State == ImportState::Same || !isUseful) file.Choice = ImportChoice::Skip;
		}
		return plan;
	}

	// ----- Copying -----

	ImportCopy::~ImportCopy()
	{
		Stop();
		if (IsRunning()) Finish();  // Takes away what is half done
	}

	void ImportCopy::Start(const ImportPlan& plan)
	{
		m_IsStopped = false;
		m_Dropped.clear();
		m_Done = m_Size = 0;
		for (const ImportFile& file : plan.Files)
		{
			if (file.Choice != ImportChoice::Skip) m_Size += file.Size;
			else if (file.IsDropped && file.State == ImportState::Same) m_Dropped.push_back(file.To);
		}
		m_Result = std::async(std::launch::async, [this, plan] { return Copy(plan); });
	}

	bool ImportCopy::IsReady() const
	{
		return m_Result.valid() && m_Result.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
	}

	// Under other names, next to the places where they go
	ImportCopy::Result ImportCopy::Copy(const ImportPlan& plan)
	{
		Result result;
		const std::vector<std::string> targets = plan.GetTargets();
		NewTexts texts(plan);
		for (size_t i = 0; i < plan.Files.size(); i++)
		{
			const ImportFile& file = plan.Files[i];
			if (file.Choice == ImportChoice::Skip) continue;
			if (m_IsStopped) result.Fault = "Stopped";
			if (!result.Fault.empty()) break;

			const fs::path target = Paths::Resolve(targets[i]);
			std::error_code error;
			std::vector<fs::path> folders;
			for (fs::path folder = target.parent_path(); folder.has_relative_path() && !fs::exists(folder, error); folder = folder.parent_path()) folders.push_back(folder);
			for (auto folder = folders.rbegin(); folder != folders.rend(); ++folder)
				if (fs::create_directory(*folder, error)) result.Folders.push_back(*folder);

			fs::path temporary = target;
			temporary += ".importing";
			result.Files.push_back({ temporary, targets[i], file.IsDropped });
			error.clear();
			if (HasNames(file.From))
			{
				std::ofstream stream(temporary, std::ios::binary);
				stream << texts.Get(file);
				stream.close();
				if (!stream) error = std::make_error_code(std::errc::io_error);
			}
			else
			{
				fs::copy_file(Paths::Resolve(file.From), temporary, fs::copy_options::overwrite_existing, error);
				std::error_code ignored;
				fs::permissions(temporary, fs::perms::owner_write, fs::perm_options::add, ignored);  // From a CD, it would be protected
			}
			if (error) result.Fault = GetName(file.From) + " cannot be copied: " + error.message();
			m_Done += file.Size;
		}
		return result;
	}

	std::string ImportCopy::Finish()
	{
		Result result = m_Result.get();
		std::error_code error;
		std::string faults;
		if (m_IsStopped || !result.Fault.empty())
		{
			// As if nothing had happened
			for (const Copied& file : result.Files) fs::remove(file.Temporary, error);
			for (auto folder = result.Folders.rbegin(); folder != result.Folders.rend(); ++folder) fs::remove(*folder, error);  // Only if it is empty
			return m_IsStopped ? "" : result.Fault;
		}
		for (const Copied& file : result.Files)
		{
			const fs::path target = Paths::Resolve(file.Target);
			error.clear();
			if (IsThere(file.Target) && !MoveToTrash(target)) error = std::make_error_code(std::errc::permission_denied);
			if (!error) fs::rename(file.Temporary, target, error);
			if (!error)
			{
				if (file.IsDropped) m_Dropped.push_back(file.Target);
				continue;
			}
			std::error_code ignored;
			fs::remove(file.Temporary, ignored);
			faults += (faults.empty() ? "These files could not be replaced:\n" : "\n") + file.Target;
		}
		return faults;
	}
}
