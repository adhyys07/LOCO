#pragma once
#include <memory>
#include <string>

class Node;

namespace SceneIO {
bool serialize(const Node* root, std::string& out, std::string& error);
std::unique_ptr<Node> deserialize(const std::string& data, std::string& error);
bool save(const Node* root, const std::string& path, std::string& error);
std::unique_ptr<Node> load(const std::string& path, std::string& error);
}
