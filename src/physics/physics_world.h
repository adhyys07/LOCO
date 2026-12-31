#pragma once
#include "physics/collision.h"
#include "physics/spatial_hash.h"
#include <cstdint>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

class Node;
class CollisionObject2D;
class RigidBody2D;
class Area2D;

struct Contact
{
    CollisionObject2D* collider = nullptr;
    Vector2 normal;
    float   depth = 0;
};

struct RaycastResult
{
    CollisionObject2D* collider = nullptr;
    Vector2 position;
    Vector2 normal;
};

class PhysicsWorld {
public:
    Vector2 gravity{0.0f, 980.0f};   
    int     solver_iterations = 8;

    void sync(Node* root);  
    void step(float dt);

    bool deepest_penetration(const CollisionObject2D& body, Contact& out) const;
    bool raycast(const Vector2& from, const Vector2& to, RaycastResult& out,
                 uint32_t mask = 0xFFFFFFFFu,
                 const CollisionObject2D* exclude = nullptr) const;
    std::vector<CollisionObject2D*> query_point(const Vector2& p,
                                                uint32_t mask = 0xFFFFFFFFu) const;

    void refresh(const CollisionObject2D& body);


private:
    struct SolverContact
    {
        RigidBody2D*       a = nullptr;   
        CollisionObject2D* b = nullptr;
        RigidBody2D*       rb = nullptr;  
        Vector2 normal;  
        float depth = 0, friction = 0, bounce = 0;
        float invMassSum = 0, targetVn = 0;
        float jn = 0, jt = 0;
    };

    struct Impulse { float jn, jt; };
    using PairKey = std::pair<uint64_t, uint64_t>;

    void collect(Node* n);
    void rebuild_broadphase();
    void find_contacts();
    void warm_start();
    void solve_contact(SolverContact& c);
    void apply_impulse(SolverContact& c, float jn, float jt);
    void store_impulses();
    void correct_positions();
    void update_areas();

    std::vector<CollisionObject2D*> m_bodies;   
    std::vector<RigidBody2D*>       m_rigid;
    std::vector<Area2D*>            m_areas;
    std::unordered_map<uint64_t, CollisionObject2D*> m_live; 
    std::vector<SolverContact>      m_contacts;
    std::map<PairKey, Impulse>      m_lastImpulses;   
    SpatialHash                     m_hash;
    mutable std::vector<int>        m_candidates;
};
    
    

