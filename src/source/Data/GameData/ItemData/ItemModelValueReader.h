#pragma once

#include "Data/GameData/Common/BoneRef.h"
#include "Data/GameData/Common/MeshRef.h"
#include "Data/GameData/ItemData/ItemModelJsonValues.h"

#include <array>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace Data::Items::ModelJson
{
// Reads the values of one object of a model; the issues name the field as
// "object.key".
class ItemModelValueReader
{
public:
    ItemModelValueReader(const Json::OrderedJson& json, std::string objectKey, const ReportIssue& report);

    bool ReadNumber(const char* key, double& value, bool mustBePositive);
    // Reads a list of minCount to values.size() numbers.
    bool ReadNumbers(const char* key, std::span<double> values, size_t minCount);
    // Reads a whole number from 0 to maxValue.
    bool ReadIndex(const char* key, int& value, int maxValue);
    // Reads a mesh: a whole number from 0 to maxValue, or the name of a part of the model.
    bool ReadMesh(const char* key, Data::MeshRef& value, int maxValue);
    // Reads a list of at least one mesh, each a number from 0 to maxValue or a part name.
    bool ReadMeshes(const char* key, std::vector<Data::MeshRef>& values, int maxValue);
    // Reads a bone: a whole number from 0 to maxValue, or the bone's name.
    bool ReadBone(const char* key, Data::BoneRef& value, int maxValue);
    // Reads a whole number from minValue to maxValue.
    bool ReadInteger(const char* key, int& value, int minValue, int maxValue);
    // Reads a list of at least one whole number from 0 to maxValue.
    bool ReadIndexes(const char* key, std::vector<int>& values, int maxValue);
    // Reads one whole number from 0 to maxValue for every item level, or a list
    // of one for each item level 0 to 15.
    bool ReadPerLevelIndexes(const char* key, std::array<int, ItemLevelCount>& values, int maxValue);
    bool ReadBool(const char* key, bool& value);
    // Reads a name of letters and digits.
    bool ReadName(const char* key, std::string& value);

    // Marks the key as read and returns its value, or null when the object
    // does not have it; for values the Read functions above do not cover.
    const Json::OrderedJson* ReadJson(const char* key);

    bool Has(const char* key) const;
    void Fatal(const char* key, const std::string& message);
    void WarnAboutUnknownKeys();

private:
    const Json::OrderedJson* Find(const char* key);

    const Json::OrderedJson& m_json;
    std::string m_objectKey;
    const ReportIssue& m_report;
    std::set<std::string, std::less<>> m_knownKeys;
};
// A mesh as the file writes it: its number, or its part name.
Json::OrderedJson WriteMesh(const Data::MeshRef& mesh);
Json::OrderedJson WriteMeshes(std::span<const Data::MeshRef> meshes);
} // namespace Data::Items::ModelJson
