#pragma once
#include "platform/XeenGameImport.h"
#include <fstream>
#include <stdexcept>
// A folder on this computer in place of the phone's document provider.
class XeenImportFolder : public mmodern::XeenImportSource {
public:
	explicit XeenImportFolder(std::filesystem::path root) : _root(std::move(root)) {}
	std::vector<Entry> list(const std::string &id) override {
		std::vector<Entry> result;
		for (const auto &item : std::filesystem::directory_iterator(id.empty() ? _root : std::filesystem::u8path(id))) {
			const bool folder = item.is_directory();
			result.push_back({item.path().filename().u8string(), item.path().u8string(), folder ? -1 : std::int64_t(item.file_size()), folder});
		}
		return result;
	}
	Reader open(const Entry &file) override {
		auto input = std::make_shared<std::ifstream>(std::filesystem::u8path(file.id), std::ios::binary);
		if (!*input) throw std::runtime_error("Cannot open " + file.name);
		return [input](char *data, std::size_t size) {
			input->read(data, std::streamsize(size));
			return std::size_t(input->gcount());
		};
	}
private:
	std::filesystem::path _root;
};
