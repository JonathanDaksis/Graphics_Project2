#pragma once
// anim/Animator.h - plays a model's animation (Member A, for the player).
// Follows learnopengl's "Skeletal Animation" chapter (Bone, Animation, Animator).

#include <glm/glm.hpp>                   // vec3, mat4
#include <glm/gtc/matrix_transform.hpp>  // glm::translate, glm::rotate, glm::scale
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL          // needed for glm/gtx (quaternion -> matrix)
#endif
#include <glm/gtc/quaternion.hpp>        // glm::quat, glm::slerp
#include <glm/gtx/quaternion.hpp>        // glm::toMat4
#include <assimp/Importer.hpp>           // Assimp: reads the animation from the model file
#include <assimp/scene.h>
#include <cmath>                         // std::sin, std::cos, std::fmod
#include <iostream>                      // error messages
#include <map>                           // std::map (bone name -> info)
#include <string>
#include <vector>

#include "anim/SkinnedModel.h"           // SkinnedModel, NodeData, BoneInfo, MAX_BONES

namespace anim
{
    // One keyframe: a value and the time it is reached (in animation ticks).
    struct KeyPosition { glm::vec3 position; float timeStamp; };      // position keyframe
    struct KeyRotation { glm::quat orientation; float timeStamp; };   // rotation keyframe
    struct KeyScale    { glm::vec3 scale; float timeStamp; };         // scale keyframe

    // Assimp -> glm conversions
    inline glm::vec3 toGlm(const aiVector3D& v) { return glm::vec3(v.x, v.y, v.z); }
    inline glm::quat toGlm(const aiQuaternion& q) { return glm::quat(q.w, q.x, q.y, q.z); }

    // ---- BONE ----
    // learnopengl's Bone: one bone's keyframes, and its local matrix at a given time.
    class Bone
    {
    public:
        // Copy the bone's keyframes out of the file's animation channel.
        Bone(const std::string& name, int ID, const aiNodeAnim* channel) : m_Name(name), m_ID(ID)
        {
            for (unsigned int i = 0; i < channel->mNumPositionKeys; ++i)   // position keyframes
                m_Positions.push_back({ toGlm(channel->mPositionKeys[i].mValue), (float)channel->mPositionKeys[i].mTime });
            for (unsigned int i = 0; i < channel->mNumRotationKeys; ++i)   // rotation keyframes
                m_Rotations.push_back({ toGlm(channel->mRotationKeys[i].mValue), (float)channel->mRotationKeys[i].mTime });
            for (unsigned int i = 0; i < channel->mNumScalingKeys; ++i)    // scale keyframes
                m_Scales.push_back({ toGlm(channel->mScalingKeys[i].mValue), (float)channel->mScalingKeys[i].mTime });
        }

        // The bone's local matrix at this moment of the animation.
        void Update(float animationTime)
        {
            glm::mat4 translation = InterpolatePosition(animationTime);   // position between two keyframes
            glm::mat4 rotation = InterpolateRotation(animationTime);      // rotation between two keyframes
            glm::mat4 scale = InterpolateScaling(animationTime);          // scale between two keyframes
            m_LocalTransform = translation * rotation * scale;            // T * R * S
        }

        const glm::mat4& GetLocalTransform() const { return m_LocalTransform; }
        const std::string& GetBoneName() const { return m_Name; }
        int GetBoneID() const { return m_ID; }

    private:
        std::vector<KeyPosition> m_Positions;    // position keyframes
        std::vector<KeyRotation> m_Rotations;    // rotation keyframes
        std::vector<KeyScale> m_Scales;          // scale keyframes
        glm::mat4 m_LocalTransform{ 1.0f };      // the bone's matrix now (relative to its parent)
        std::string m_Name;                      // bone name in the file
        int m_ID;                                // bone index (into finalBoneMatrices)

        // The keyframe just before animationTime.
        template <typename Key>
        static int GetIndex(const std::vector<Key>& keys, float animationTime)
        {
            for (int index = 0; index < (int)keys.size() - 1; ++index)
                if (animationTime < keys[index + 1].timeStamp) return index;   // the next key is still ahead
            return (int)keys.size() - 2;                                       // past the last: use the last pair
        }

        // How far between two keyframes (0..1).
        static float GetScaleFactor(float lastTimeStamp, float nextTimeStamp, float animationTime)
        {
            float midWayLength = animationTime - lastTimeStamp;      // time since the last keyframe
            float framesDiff = nextTimeStamp - lastTimeStamp;        // time between the two keyframes
            return glm::clamp(midWayLength / framesDiff, 0.0f, 1.0f);
        }

        // Position: straight-line blend (glm::mix) between the two keyframes.
        glm::mat4 InterpolatePosition(float animationTime) const
        {
            if (m_Positions.size() == 1) return glm::translate(glm::mat4(1.0f), m_Positions[0].position);   // only one key
            int p0 = GetIndex(m_Positions, animationTime), p1 = p0 + 1;                                     // the two keys around now
            float t = GetScaleFactor(m_Positions[p0].timeStamp, m_Positions[p1].timeStamp, animationTime);
            return glm::translate(glm::mat4(1.0f), glm::mix(m_Positions[p0].position, m_Positions[p1].position, t));
        }

        // Rotation: smooth turn (glm::slerp) between the two keyframes.
        glm::mat4 InterpolateRotation(float animationTime) const
        {
            if (m_Rotations.size() == 1) return glm::toMat4(glm::normalize(m_Rotations[0].orientation));
            int p0 = GetIndex(m_Rotations, animationTime), p1 = p0 + 1;
            float t = GetScaleFactor(m_Rotations[p0].timeStamp, m_Rotations[p1].timeStamp, animationTime);
            glm::quat finalRotation = glm::slerp(m_Rotations[p0].orientation, m_Rotations[p1].orientation, t);
            return glm::toMat4(glm::normalize(finalRotation));
        }

        // Scale: straight-line blend between the two keyframes.
        glm::mat4 InterpolateScaling(float animationTime) const
        {
            if (m_Scales.size() == 1) return glm::scale(glm::mat4(1.0f), m_Scales[0].scale);
            int p0 = GetIndex(m_Scales, animationTime), p1 = p0 + 1;
            float t = GetScaleFactor(m_Scales[p0].timeStamp, m_Scales[p1].timeStamp, animationTime);
            return glm::scale(glm::mat4(1.0f), glm::mix(m_Scales[p0].scale, m_Scales[p1].scale, t));
        }
    };

    // ---- ANIMATION ----
    // learnopengl's Animation: the file's first animation, its bones and the node tree.
    class Animation
    {
    public:
        Animation(const std::string& animationPath, SkinnedModel* model)
        {
            Assimp::Importer importer;
            const aiScene* scene = importer.ReadFile(animationPath, aiProcess_Triangulate);   // read the file
            if (!scene || !scene->mRootNode || scene->mNumAnimations == 0)                   // no animation in it
            {
                std::cout << "ERROR: no animation in " << animationPath << std::endl;
                return;
            }
            const aiAnimation* animation = scene->mAnimations[0];                // the first animation
            m_Duration = (float)animation->mDuration;                             // its length, in ticks
            m_TicksPerSecond = animation->mTicksPerSecond > 0.0 ? (float)animation->mTicksPerSecond : 25.0f;   // ticks per second (25 if unset)
            ReadHierarchyData(m_RootNode, scene->mRootNode);                      // copy the skeleton's node tree
            ReadMissingBones(animation, *model);                                  // make a Bone for each animated node
        }

        // The Bone with this name, or nullptr if that node is not animated.
        Bone* FindBone(const std::string& name)
        {
            for (Bone& bone : m_Bones)
                if (bone.GetBoneName() == name) return &bone;
            return nullptr;
        }

        float GetTicksPerSecond() const { return m_TicksPerSecond; }
        float GetDuration() const { return m_Duration; }
        const NodeData& GetRootNode() const { return m_RootNode; }
        const std::map<std::string, BoneInfo>& GetBoneIDMap() const { return m_BoneInfoMap; }

    private:
        float m_Duration = 0.0f;                          // animation length (ticks)
        float m_TicksPerSecond = 25.0f;                   // animation speed
        std::vector<Bone> m_Bones;                        // every animated bone
        NodeData m_RootNode;                              // the skeleton's node tree
        std::map<std::string, BoneInfo> m_BoneInfoMap;    // bone name -> id and offset matrix

        // Bones that move in the animation but carry no vertices get an ID too.
        void ReadMissingBones(const aiAnimation* animation, SkinnedModel& model)
        {
            std::map<std::string, BoneInfo>& boneInfoMap = model.boneInfoMap;   // the model's bones
            int& boneCount = model.boneCounter;                                 // how many it has
            for (unsigned int i = 0; i < animation->mNumChannels; i++)          // each animated node
            {
                const aiNodeAnim* channel = animation->mChannels[i];
                std::string boneName = channel->mNodeName.data;
                if (boneInfoMap.find(boneName) == boneInfoMap.end())            // not a bone of the mesh yet
                {
                    boneInfoMap[boneName].id = boneCount;                       // give it the next id
                    boneInfoMap[boneName].offset = glm::mat4(1.0f);
                    boneCount++;
                }
                m_Bones.push_back(Bone(boneName, boneInfoMap[boneName].id, channel));   // read its keyframes
            }
            m_BoneInfoMap = boneInfoMap;
        }

        // Copy Assimp's node tree (names, matrices, children) into our own NodeData tree.
        static void ReadHierarchyData(NodeData& dest, const aiNode* src)
        {
            dest.name = src->mName.data;                               // node name
            dest.transformation = toGlm(src->mTransformation);        // its matrix relative to its parent
            for (unsigned int i = 0; i < src->mNumChildren; i++)       // and all its children
            {
                NodeData newData;
                ReadHierarchyData(newData, src->mChildren[i]);
                dest.children.push_back(newData);
            }
        }
    };

    // The bones the walk turns (names from the model's skeleton).
    struct WalkBones
    {
        std::string pelvis, head;                                  // hips and head (give the model's up direction)
        std::string leftThigh, rightThigh, leftCalf, rightCalf;    // the leg bones that swing
    };

    // ---- ANIMATOR ----
    // learnopengl's Animator, plus the walk.
    class Animator
    {
    public:
        std::vector<glm::mat4> finalBoneMatrices;   // one matrix per bone, sent to skinned.vert every frame
        glm::vec3 up{ 0, 1, 0 }, left{ 1, 0, 0 }, forward{ 0, 0, 1 };   // the model's, from its skeleton

        // ---- WALK SIZE (degrees) ----
        // legSwing: how far each thigh swings forward / back. kneeBend: how far the knee bends
        // as the leg comes forward. Bigger = longer, more exaggerated steps.
        // (Step speed is Player::animate's STRIDE, in Player.h.)
        float legSwing = 22.0f, kneeBend = 35.0f;

        Animator(Animation* animation, WalkBones bones) : m_CurrentAnimation(animation), walk(std::move(bones))
        {
            finalBoneMatrices.assign(MAX_BONES, glm::mat4(1.0f));   // start with every bone unmoved
            // Standing, at the start of the animation: where are the hips, head and thighs?
            UpdateAnimation(0.0f);
            up = glm::normalize(globals[walk.head] - globals[walk.pelvis]);               // model up: hips -> head
            left = glm::normalize(globals[walk.leftThigh] - globals[walk.rightThigh]);    // model left: right thigh -> left thigh
            left = glm::normalize(left - up * glm::dot(left, up));                        // make left exactly at right angles to up
            forward = glm::cross(left, up);                                               // model forward: at right angles to both
        }

        // dt: seconds. walkPhase: radians, one stride per 2*pi. walkAmount: 0 = standing, 1 = walking.
        void UpdateAnimation(float dt, float walkPhase = 0.0f, float walkAmount = 0.0f)
        {
            if (!m_CurrentAnimation || m_CurrentAnimation->GetDuration() <= 0.0f) return;   // no animation
            phase = walkPhase;                                                              // remember the walk for walkTurn
            amount = walkAmount;
            m_CurrentTime += m_CurrentAnimation->GetTicksPerSecond() * dt;                  // advance the animation clock (ticks)
            m_CurrentTime = std::fmod(m_CurrentTime, m_CurrentAnimation->GetDuration());   // loop back to the start at the end
            CalculateBoneTransform(&m_CurrentAnimation->GetRootNode(), glm::mat4(1.0f));    // compute every bone's matrix
        }

    private:
        Animation* m_CurrentAnimation;              // the animation playing
        float m_CurrentTime = 0.0f;                 // where in it we are (ticks)
        WalkBones walk;                             // the walk's bone names
        float phase = 0.0f, amount = 0.0f;          // walk phase (radians) and walk amount (0..1)
        std::map<std::string, glm::vec3> globals;   // where the walk's bones are (model space)

        // A turn about a model-space axis, in the frame whose global matrix is `global`.
        static glm::mat4 turn(const glm::mat4& global, float degrees, glm::vec3 modelAxis)
        {
            glm::vec3 local = glm::normalize(glm::inverse(glm::mat3(global)) * modelAxis);   // the axis, in the bone's own frame
            return glm::rotate(glm::mat4(1.0f), glm::radians(degrees), local);              // rotation about it
        }

        // ---- WALK LEG SWING ----
        // The walk's extra turn for this bone (identity for the rest). About the model's left
        // axis, a negative angle swings a hanging limb forward.
        glm::mat4 walkTurn(const std::string& name, const glm::mat4& global) const
        {
            if (amount <= 0.0f) return glm::mat4(1.0f);   // standing: no extra turn
            float s = std::sin(phase) * amount;   // > 0: left leg forward
            // A knee bends while its leg swings forward (the swing is sin, its speed cos).
            float leftKnee = glm::max(0.0f, std::cos(phase)) * amount;    // left knee bend 0..1
            float rightKnee = glm::max(0.0f, -std::cos(phase)) * amount;  // right knee bend 0..1
            if (name == walk.leftThigh)     return turn(global, -legSwing * s, left);         // left thigh swings
            if (name == walk.rightThigh)    return turn(global, legSwing * s, left);          // right thigh swings the other way
            if (name == walk.leftCalf)      return turn(global, kneeBend * leftKnee, left);   // left knee bends
            if (name == walk.rightCalf)     return turn(global, kneeBend * rightKnee, left);  // right knee bends
            return glm::mat4(1.0f);                                                           // any other bone: no change
        }

        // Walk the node tree from the root: each bone's global matrix = parent's global x its own local matrix.
        void CalculateBoneTransform(const NodeData* node, glm::mat4 parentTransform)
        {
            const std::string& nodeName = node->name;
            glm::mat4 nodeTransform = node->transformation;            // the node's matrix from the file

            Bone* bone = m_CurrentAnimation->FindBone(nodeName);
            if (bone)                                                  // this node is animated
            {
                bone->Update(m_CurrentTime);                           // its matrix at this moment
                nodeTransform = bone->GetLocalTransform();
            }

            glm::mat4 globalTransformation = parentTransform * nodeTransform;                          // into model space
            globalTransformation = globalTransformation * walkTurn(nodeName, globalTransformation);    // add the walk's leg swing
            globals[nodeName] = glm::vec3(globalTransformation[3]);                                   // remember where the bone is

            const auto& boneInfoMap = m_CurrentAnimation->GetBoneIDMap();
            auto it = boneInfoMap.find(nodeName);
            if (it != boneInfoMap.end() && it->second.id < MAX_BONES)                                 // a bone that moves vertices
                finalBoneMatrices[it->second.id] = globalTransformation * it->second.offset;           // the matrix the shader uses

            for (const NodeData& child : node->children)               // then all its children
                CalculateBoneTransform(&child, globalTransformation);
        }
    };
}
