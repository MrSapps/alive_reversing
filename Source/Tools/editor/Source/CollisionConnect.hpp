#pragma once

class Model;
class CollisionObject;

class CollisionConnect final
{
public:
    // Snaps the nearest pair of endpoints between two collision lines together and links them
    // through CollisionObject::mNext/mPrevious. Must be called inside a transaction (the lines'
    // ends and links are changed through the Model, so it is one undo step).
    static void Connect(Model& model, CollisionObject* pLineA, CollisionObject* pLineB);
};
