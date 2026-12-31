#pragma once
#include "servers/rendering_server.h"

class Node;

class PhysicsDebugDraw {
public:
    void draw(Node* root, RenderingServer& rs);

private:
    void draw_node(Node* n , RenderingServer& rs);
    TextureID m_circle = 0;
};