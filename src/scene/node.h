#pragma once
#include <string>
#include <vector>
#include <memory>
class Node {
public:
    class MutationScope {
    public:
        MutationScope() { ++s_mutationDepth; }
        ~MutationScope() {
            if (--s_mutationDepth == 0) flush_removals();
        }
        MutationScope(const MutationScope&) = delete;
        MutationScope& operator=(const MutationScope&) = delete;
    };
    virtual ~Node() = default;
    virtual const char* get_class() const { return "Node"; }

    virtual void _ready() {}
    virtual void _process(float dt) {}

    Node* add_child(std::unique_ptr<Node> child) {
        child->m_parent = this;
        Node* raw = child.get();
        m_children.push_back(std::move(child));
        return raw;
    }

    // Detach and destroy a direct child. The editor needs this for
    // its delete button; games need it for despawning.
    bool remove_child(Node* child) {
        for (auto it = m_children.begin(); it != m_children.end(); ++it) {
            if (it->get() == child) {
                if (s_mutationDepth) {
                    s_pendingRemovals.push_back({this, child, m_lifetime});
                } else {
                    m_children.erase(it);
                }
                return true;
            }
        }
        return false;
    }

    Node* get_parent() const { return m_parent; }
    const std::vector<std::unique_ptr<Node>>& get_children() const { return m_children; }

    Node* get_node(const std::string& name) const {
        for (auto& c : m_children) if (c->m_name == name) return c.get();
        return nullptr;
    }

    void set_name(const std::string& n) { m_name = n; }
    const std::string& get_name() const { return m_name; }

    void propagate_ready() {
        _ready();
        std::vector<Node*> children;
        for (auto& c : m_children) children.push_back(c.get());
        for (Node* c : children) c->propagate_ready();
    }
    void propagate_process(float dt) {
        _process(dt);
        std::vector<Node*> children;
        for (auto& c : m_children) children.push_back(c.get());
        for (Node* c : children) c->propagate_process(dt);
    }

private:
    struct PendingRemoval {
        Node* parent;
        Node* child;
        std::weak_ptr<int> parentLifetime;
    };
    static void flush_removals() {
        auto pending = std::move(s_pendingRemovals);
        s_pendingRemovals.clear();
        for (const auto& removal : pending)
            if (!removal.parentLifetime.expired())
                removal.parent->remove_child(removal.child);
    }
    inline static int s_mutationDepth = 0;
    inline static std::vector<PendingRemoval> s_pendingRemovals;
    std::shared_ptr<int> m_lifetime = std::make_shared<int>(0);

protected:
    std::string m_name = "Node";
    Node* m_parent = nullptr;
    std::vector<std::unique_ptr<Node>> m_children;
};
