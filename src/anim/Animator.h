#pragma once
// Plays a model's animation (Member A, for the player). Follows learnopengl's "Skeletal
// Animation" chapter: its Bone (keyframes, interpolated with glm::mix / glm::slerp),
// Animation (ReadMissingBones, ReadHierarchyData) and Animator (UpdateAnimation,
// CalculateBoneTransform).
//
// Addition for the walk: the doctor's file has one animation, standing (an idle: he reads his
// clipboard and clicks his pen). While he walks, his legs also swing (his arms keep reading): in CalculateBoneTransform those bones are turned a
// little more, by a sine of the walk phase. A bone turns in its own frame, so each turn's
// axis (in the model's space) is carried into the bone's frame with the inverse of its
// global matrix. The model's own up / left / forward come from its skeleton.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <cmath>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "anim/SkinnedModel.h"

namespace anim
{
    struct KeyPosition { glm::vec3 position; float timeStamp; };
    struct KeyRotation { glm::quat orientation; float timeStamp; };
    struct KeyScale    { glm::vec3 scale; float timeStamp; };

    inline glm::vec3 toGlm(const aiVector3D& v) { return glm::vec3(v.x, v.y, v.z); }
    inline glm::quat toGlm(const aiQuaternion& q) { return glm::quat(q.w, q.x, q.y, q.z); }

    // learnopengl's Bone: one bone's keyframes, and its local matrix at a given time.
    class Bone
    {
    public:
        Bone(const std::string& name, int ID, const aiNodeAnim* channel) : m_Name(name), m_ID(ID)
        {
            for (unsigned int i = 0; i < channel->mNumPositionKeys; ++i)
                m_Positions.push_back({ toGlm(channel->mPositionKeys[i].mValue), (float)channel->mPositionKeys[i].mTime });
            for (unsigned int i = 0; i < channel->mNumRotationKeys; ++i)
                m_Rotations.push_back({ toGlm(channel->mRotationKeys[i].mValue), (float)channel->mRotationKeys[i].mTime });
            for (unsigned int i = 0; i < channel->mNumScalingKeys; ++i)
                m_Scales.push_back({ toGlm(channel->mScalingKeys[i].mValue), (float)channel->mScalingKeys[i].mTime });
        }

        void Update(float animationTime)
        {
            glm::mat4 translation = InterpolatePosition(animationTime);
            glm::mat4 rotation = InterpolateRotation(animationTime);
            glm::mat4 scale = InterpolateScaling(animationTime);
            m_LocalTransform = translation * rotation * scale;
        }

        const glm::mat4& GetLocalTransform() const { return m_LocalTransform; }
        const std::string& GetBoneName() const { return m_Name; }
        int GetBoneID() const { return m_ID; }

    private:
        std::vector<KeyPosition> m_Positions;
        std::vector<KeyRotation> m_Rotations;
        std::vector<KeyScale> m_Scales;
        glm::mat4 m_LocalTransform{ 1.0f };
        std::string m_Name;
        int m_ID;

        // The keyframe just before animationTime.
        template <typename Key>
        static int GetIndex(const std::vector<Key>& keys, float animationTime)
        {
            for (int index = 0; index < (int)keys.size() - 1; ++index)
                if (animationTime < keys[index + 1].timeStamp) return index;
            return (int)keys.size() - 2;
        }

        // How far between two keyframes (0..1).
        static float GetScaleFactor(float lastTimeStamp, float nextTimeStamp, float animationTime)
        {
            float midWayLength = animationTime - lastTimeStamp;
            float framesDiff = nextTimeStamp - lastTimeStamp;
            return glm::clamp(midWayLength / framesDiff, 0.0f, 1.0f);
        }

        glm::mat4 InterpolatePosition(float animationTime) const
        {
            if (m_Positions.size() == 1) return glm::translate(glm::mat4(1.0f), m_Positions[0].position);
            int p0 = GetIndex(m_Positions, animationTime), p1 = p0 + 1;
            float t = GetScaleFactor(m_Positions[p0].timeStamp, m_Positions[p1].timeStamp, animationTime);
            return glm::translate(glm::mat4(1.0f), glm::mix(m_Positions[p0].position, m_Positions[p1].position, t));
        }

        glm::mat4 InterpolateRotation(float animationTime) const
        {
            if (m_Rotations.size() == 1) return glm::toMat4(glm::normalize(m_Rotations[0].orientation));
            int p0 = GetIndex(m_Rotations, animationTime), p1 = p0 + 1;
            float t = GetScaleFactor(m_Rotations[p0].timeStamp, m_Rotations[p1].timeStamp, animationTime);
            glm::quat finalRotation = glm::slerp(m_Rotations[p0].orientation, m_Rotations[p1].orientation, t);
            return glm::toMat4(glm::normalize(finalRotation));
        }

        glm::mat4 InterpolateScaling(float animationTime) const
        {
            if (m_Scales.size() == 1) return glm::scale(glm::mat4(1.0f), m_Scales[0].scale);
            int p0 = GetIndex(m_Scales, animationTime), p1 = p0 + 1;
            float t = GetScaleFactor(m_Scales[p0].timeStamp, m_Scales[p1].timeStamp, animationTime);
            return glm::scale(glm::mat4(1.0f), glm::mix(m_Scales[p0].scale, m_Scales[p1].scale, t));
        }
    };

    // learnopengl's Animation: the file's first animation, its bones and the node tree.
    class Animation
    {
    public:
        Animation(const std::string& animationPath, SkinnedModel* model)
        {
            Assimp::Importer importer;
            const aiScene* scene = importer.ReadFile(animationPath, aiProcess_Triangulate);
            if (!scene || !scene->mRootNode || scene->mNumAnimations == 0)
            {
                std::cout << "ERROR: no animation in " << animationPath << std::endl;
                return;
            }
            const aiAnimation* animation = scene->mAnimations[0];
            m_Duration = (float)animation->mDuration;
            m_TicksPerSecond = animation->mTicksPerSecond > 0.0 ? (float)animation->mTicksPerSecond : 25.0f;
            ReadHierarchyData(m_RootNode, scene->mRootNode);
            ReadMissingBones(animation, *model);
        }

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
        float m_Duration = 0.0f;
        float m_TicksPerSecond = 25.0f;
        std::vector<Bone> m_Bones;
        NodeData m_RootNode;
        std::map<std::string, BoneInfo> m_BoneInfoMap;

        // Bones that move in the animation but carry no vertices get an ID too.
        void ReadMissingBones(const aiAnimation* animation, SkinnedModel& model)
        {
            std::map<std::string, BoneInfo>& boneInfoMap = model.boneInfoMap;
            int& boneCount = model.boneCounter;
            for (unsigned int i = 0; i < animation->mNumChannels; i++)
            {
                const aiNodeAnim* channel = animation->mChannels[i];
                std::string boneName = channel->mNodeName.data;
                if (boneInfoMap.find(boneName) == boneInfoMap.end())
                {
                    boneInfoMap[boneName].id = boneCount;
                    boneInfoMap[boneName].offset = glm::mat4(1.0f);
                    boneCount++;
                }
                m_Bones.push_back(Bone(boneName, boneInfoMap[boneName].id, channel));
            }
            m_BoneInfoMap = boneInfoMap;
        }

        static void ReadHierarchyData(NodeData& dest, const aiNode* src)
        {
            dest.name = src->mName.data;
            dest.transformation = toGlm(src->mTransformation);
            for (unsigned int i = 0; i < src->mNumChildren; i++)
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
        std::string pelvis, head;
        std::string leftThigh, rightThigh, leftCalf, rightCalf;
    };

    // learnopengl's Animator, plus the walk.
    class Animator
    {
    public:
        std::vector<glm::mat4> finalBoneMatrices;
        glm::vec3 up{ 0, 1, 0 }, left{ 1, 0, 0 }, forward{ 0, 0, 1 };   // the model's, from its skeleton

        // Degrees.
        float legSwing = 22.0f, kneeBend = 35.0f;

        Animator(Animation* animation, WalkBones bones) : m_CurrentAnimation(animation), walk(std::move(bones))
        {
            finalBoneMatrices.assign(MAX_BONES, glm::mat4(1.0f));
            // Standing, at the start of the animation: where are the hips, head and thighs?
            UpdateAnimation(0.0f);
            up = glm::normalize(globals[walk.head] - globals[walk.pelvis]);
            left = glm::normalize(globals[walk.leftThigh] - globals[walk.rightThigh]);
            left = glm::normalize(left - up * glm::dot(left, up));
            forward = glm::cross(left, up);
        }

        // dt: seconds. walkPhase: radians, one stride per 2*pi. walkAmount: 0 = standing, 1 = walking.
        void UpdateAnimation(float dt, float walkPhase = 0.0f, float walkAmount = 0.0f)
        {
            if (!m_CurrentAnimation || m_CurrentAnimation->GetDuration() <= 0.0f) return;
            phase = walkPhase;
            amount = walkAmount;
            m_CurrentTime += m_CurrentAnimation->GetTicksPerSecond() * dt;
            m_CurrentTime = std::fmod(m_CurrentTime, m_CurrentAnimation->GetDuration());
            CalculateBoneTransform(&m_CurrentAnimation->GetRootNode(), glm::mat4(1.0f));
        }

    private:
        Animation* m_CurrentAnimation;
        float m_CurrentTime = 0.0f;
        WalkBones walk;
        float phase = 0.0f, amount = 0.0f;
        std::map<std::string, glm::vec3> globals;   // where the walk's bones are (model space)

        // A turn about a model-space axis, in the frame whose global matrix is `global`.
        static glm::mat4 turn(const glm::mat4& global, float degrees, glm::vec3 modelAxis)
        {
            glm::vec3 local = glm::normalize(glm::inverse(glm::mat3(global)) * modelAxis);
            return glm::rotate(glm::mat4(1.0f), glm::radians(degrees), local);
        }

        // The walk's extra turn for this bone (identity for the rest). About the model's left
        // axis, a negative angle swings a hanging limb forward.
        glm::mat4 walkTurn(const std::string& name, const glm::mat4& global) const
        {
            if (amount <= 0.0f) return glm::mat4(1.0f);
            float s = std::sin(phase) * amount;   // > 0: left leg forward
            // A knee bends while its leg swings forward (the swing is sin, its speed cos).
            float leftKnee = glm::max(0.0f, std::cos(phase)) * amount;
            float rightKnee = glm::max(0.0f, -std::cos(phase)) * amount;
            if (name == walk.leftThigh)     return turn(global, -legSwing * s, left);
            if (name == walk.rightThigh)    return turn(global, legSwing * s, left);
            if (name == walk.leftCalf)      return turn(global, kneeBend * leftKnee, left);
            if (name == walk.rightCalf)     return turn(global, kneeBend * rightKnee, left);
            return glm::mat4(1.0f);
        }

        void CalculateBoneTransform(const NodeData* node, glm::mat4 parentTransform)
        {
            const std::string& nodeName = node->name;
            glm::mat4 nodeTransform = node->transformation;

            Bone* bone = m_CurrentAnimation->FindBone(nodeName);
            if (bone)
            {
                bone->Update(m_CurrentTime);
                nodeTransform = bone->GetLocalTransform();
            }

            glm::mat4 globalTransformation = parentTransform * nodeTransform;
            globalTransformation = globalTransformation * walkTurn(nodeName, globalTransformation);
            globals[nodeName] = glm::vec3(globalTransformation[3]);

            const auto& boneInfoMap = m_CurrentAnimation->GetBoneIDMap();
            auto it = boneInfoMap.find(nodeName);
            if (it != boneInfoMap.end() && it->second.id < MAX_BONES)
                finalBoneMatrices[it->second.id] = globalTransformation * it->second.offset;

            for (const NodeData& child : node->children)
                CalculateBoneTransform(&child, globalTransformation);
        }
    };
}
