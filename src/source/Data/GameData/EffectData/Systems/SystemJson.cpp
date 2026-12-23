#include "Data/GameData/EffectData/Systems/SystemJson.h"

#include "Data/GameData/EffectData/EffectKind.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <unordered_map>

namespace Data::Effects::Systems
{
namespace
{
using Items::ItemDataIssue;
using Items::ItemDataIssueSeverity;
using Json::OrderedJson;

constexpr int MaxCapacity = 4096;
constexpr int MaxCurveKeys = 64;

// Reads one file, reporting into `issues` with the file and a field path.
class Reader
{
public:
    Reader(const std::string& path, const ModuleLookup& modules, std::vector<ItemDataIssue>& issues)
        : m_path(path), m_modules(modules), m_issues(issues)
    {
    }

    bool fatal = false;

    void Fatal(const std::string& field, const std::string& message)
    {
        fatal = true;
        Add(ItemDataIssueSeverity::Fatal, field, message);
    }

    void Warn(const std::string& field, const std::string& message)
    {
        Add(ItemDataIssueSeverity::Warning, field, message);
    }

    void Known(const OrderedJson& json, const Json::KeySet& keys, const std::string& prefix)
    {
        Json::WarnAboutUnknownKeys(json, keys, prefix, [this](const std::string& field, const std::string& message)
                                   { Warn(field, message); });
    }

    ValueIssues ForValues()
    {
        return {[this](const std::string& field, const std::string& message) { Fatal(field, message); },
                [this](const std::string& field, const std::string& message) { Warn(field, message); }};
    }

    const ModuleLookup& modules() const
    {
        return m_modules;
    }

private:
    void Add(ItemDataIssueSeverity severity, const std::string& field, const std::string& message)
    {
        m_issues.push_back({severity, m_path, ItemDataIssue::NoItem, ItemDataIssue::NoItem, field, message});
    }

    const std::string& m_path;
    const ModuleLookup& m_modules;
    std::vector<ItemDataIssue>& m_issues;
};

std::string Join(const std::string& prefix, const std::string& key)
{
    return prefix.empty() ? key : prefix + "." + key;
}

bool ReadNumberOf(const OrderedJson& json, float& value)
{
    if (!json.is_number())
    {
        return false;
    }
    const double number = json.get<double>();
    if (!std::isfinite(number))
    {
        return false;
    }
    value = static_cast<float>(number);
    return true;
}

// A number for a scalar, an array of 3 for a vector, an array of 3 or 4 for a colour with alpha (alpha 1 when left
// out).
bool ReadComponents(const OrderedJson& json, ValueSize size, Components& out)
{
    out = {0.f, 0.f, 0.f, 1.f};
    if (size == ValueSize::Scalar)
    {
        return ReadNumberOf(json, out[0]);
    }
    const size_t count = static_cast<size_t>(size);
    if (!json.is_array() || json.size() < 3 || json.size() > count)
    {
        return false;
    }
    for (size_t i = 0; i < json.size(); ++i)
    {
        if (!ReadNumberOf(json[i], out[i]))
        {
            return false;
        }
    }
    return true;
}

std::string DescribeSize(ValueSize size)
{
    switch (size)
    {
    case ValueSize::Scalar:
        return "a number";
    case ValueSize::Vector3:
        return "an array of 3 numbers";
    case ValueSize::Vector4:
        return "an array of 3 or 4 numbers";
    }
    return "a number";
}

bool InBounds(const ParamSpec& spec, const Components& value)
{
    if (spec.size != ValueSize::Scalar)
    {
        return true;
    }
    return (!spec.min || value[0] >= *spec.min) && (!spec.max || value[0] <= *spec.max);
}

std::string DescribeBounds(const ParamSpec& spec)
{
    std::string text = "must be";
    if (spec.min)
    {
        text += " at least " + std::to_string(*spec.min);
    }
    if (spec.min && spec.max)
    {
        text += " and";
    }
    if (spec.max)
    {
        text += " at most " + std::to_string(*spec.max);
    }
    return text;
}

bool ReadDuration(Reader& reader, const OrderedJson& json, const std::string& field, Duration& duration)
{
    if (json.is_object() && json.size() == 1)
    {
        double number = 0.0;
        if (json.contains("frames") && json["frames"].is_number())
        {
            number = json["frames"].get<double>();
        }
        else if (json.contains("seconds") && json["seconds"].is_number())
        {
            number = json["seconds"].get<double>() * ReferenceFramesPerSecond;
        }
        else
        {
            number = -1.0;
        }
        if (std::isfinite(number) && number >= 0.0)
        {
            duration.referenceFrames = number;
            return true;
        }
    }
    reader.Fatal(field, "must be {\"frames\": n} or {\"seconds\": x}, not negative");
    return false;
}

bool ReadRate(Reader& reader, const OrderedJson& json, const std::string& field, Rate& rate)
{
    if (json.is_object() && json.size() == 1)
    {
        double number = -1.0;
        if (json.contains("perFrame") && json["perFrame"].is_number())
        {
            number = json["perFrame"].get<double>();
        }
        else if (json.contains("perSecond") && json["perSecond"].is_number())
        {
            number = json["perSecond"].get<double>() / ReferenceFramesPerSecond;
        }
        if (std::isfinite(number) && number >= 0.0)
        {
            rate.perReferenceFrame = number;
            return true;
        }
    }
    reader.Fatal(field, "must be {\"perFrame\": n} or {\"perSecond\": x}, not negative");
    return false;
}

bool ReadParameterRef(Reader& reader, const OrderedJson& json, const std::string& field, ParameterRef& ref)
{
    if (!json.contains("parameter") || !json["parameter"].is_string() || json.size() != 1)
    {
        reader.Fatal(field, "must be {\"parameter\": \"<name>\"}");
        return false;
    }
    ref.name = json["parameter"].get<std::string>();
    return true;
}

bool ReadCurve(Reader& reader, const OrderedJson& json, const std::string& field, const ParamSpec& spec, Curve& curve)
{
    reader.Known(json, {"curve", "over", "interpolation"}, field + ".");
    const OrderedJson& keys = json["curve"];
    if (!keys.is_array() || keys.empty() || keys.size() > MaxCurveKeys)
    {
        reader.Fatal(field + ".curve", "must be 1 to " + std::to_string(MaxCurveKeys) + " keys [at, value]");
        return false;
    }
    if (json.contains("over"))
    {
        static const std::map<std::string, CurveDomain, std::less<>> Domains = {
            {"life", CurveDomain::Life}, {"age", CurveDomain::Age}, {"systemAge", CurveDomain::SystemAge}};
        const auto domain = json["over"].is_string() ? Domains.find(json["over"].get<std::string>()) : Domains.end();
        if (domain == Domains.end())
        {
            reader.Fatal(field + ".over", "must be \"life\", \"age\" or \"systemAge\"");
            return false;
        }
        curve.over = domain->second;
    }
    if (json.contains("interpolation"))
    {
        static const std::map<std::string, Interpolation, std::less<>> Kinds = {
            {"linear", Interpolation::Linear}, {"step", Interpolation::Step}, {"smooth", Interpolation::Smooth}};
        const auto kind =
            json["interpolation"].is_string() ? Kinds.find(json["interpolation"].get<std::string>()) : Kinds.end();
        if (kind == Kinds.end())
        {
            reader.Fatal(field + ".interpolation", "must be \"linear\", \"step\" or \"smooth\"");
            return false;
        }
        curve.interpolation = kind->second;
    }
    for (size_t i = 0; i < keys.size(); ++i)
    {
        const std::string keyField = field + ".curve[" + std::to_string(i) + "]";
        CurveKey key;
        if (!keys[i].is_array() || keys[i].size() != 2 || !ReadNumberOf(keys[i][0], key.at) ||
            !ReadComponents(keys[i][1], spec.size, key.value))
        {
            reader.Fatal(keyField, "must be [at, " + DescribeSize(spec.size) + "]");
            return false;
        }
        if (!curve.keys.empty() && key.at <= curve.keys.back().at)
        {
            reader.Fatal(keyField, "keys must rise in `at`");
            return false;
        }
        if (curve.over == CurveDomain::Life && (key.at < 0.f || key.at > 1.f))
        {
            reader.Fatal(keyField, "a key over life is at 0 to 1");
            return false;
        }
        if (!InBounds(spec, key.value))
        {
            reader.Fatal(keyField, DescribeBounds(spec));
            return false;
        }
        curve.keys.push_back(key);
    }
    return true;
}

bool ReadValue(Reader& reader, const OrderedJson& json, const std::string& field, const ParamSpec& spec, Value& value)
{
    value.size = spec.size;
    Components components;
    if (ReadComponents(json, spec.size, components))
    {
        if (!InBounds(spec, components))
        {
            reader.Fatal(field, DescribeBounds(spec));
            return false;
        }
        value.form = Constant{components};
        return true;
    }
    if (json.is_object() && json.contains("range"))
    {
        reader.Known(json, {"range"}, field + ".");
        const OrderedJson& bounds = json["range"];
        Range range;
        if (!bounds.is_array() || bounds.size() != 2 || !ReadComponents(bounds[0], spec.size, range.min) ||
            !ReadComponents(bounds[1], spec.size, range.max))
        {
            reader.Fatal(field + ".range", "must be [min, max], each " + DescribeSize(spec.size));
            return false;
        }
        if (!InBounds(spec, range.min) || !InBounds(spec, range.max))
        {
            reader.Fatal(field + ".range", DescribeBounds(spec));
            return false;
        }
        value.form = range;
        return true;
    }
    if (json.is_object() && json.contains("curve"))
    {
        Curve curve;
        if (!ReadCurve(reader, json, field, spec, curve))
        {
            return false;
        }
        value.form = std::move(curve);
        return true;
    }
    if (json.is_object() && json.contains("shape"))
    {
        if (spec.size != ValueSize::Scalar)
        {
            reader.Fatal(field, "a shape gives one number; this takes " + DescribeSize(spec.size));
            return false;
        }
        Shape shape;
        if (!ReadShape(json, field, shape, reader.ForValues()))
        {
            return false;
        }
        // These two read an item's turn or roll per drawn frame: item-look shapes. A system rolls with a range.
        if (shape.kind == ShapeKind::Turn || shape.kind == ShapeKind::Random)
        {
            reader.Fatal(field + ".shape", "\"turn\" and \"random\" are item-look shapes; use a range to roll");
            return false;
        }
        value.form = shape;
        return true;
    }
    if (json.is_object() && json.contains("parameter"))
    {
        ParameterRef ref;
        if (!ReadParameterRef(reader, json, field, ref))
        {
            return false;
        }
        value.form = ref;
        return true;
    }
    reader.Fatal(field, "must be " + DescribeSize(spec.size) + ", a range, a curve, a shape or a parameter");
    return false;
}

// A path below Data/ with '/' between folders, of letters, digits and "_- ", without "..".
bool IsDataPath(std::string_view path)
{
    if (path.empty() || path.front() == '/' || path.back() == '/' || path.find("..") != std::string_view::npos)
    {
        return false;
    }
    return std::ranges::all_of(path,
                               [](char c)
                               {
                                   return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '/' ||
                                          c == '-' || c == ' ' || c == '.';
                               });
}

// A type of an effect catalogue: "<kind>.<name>", the kind as the catalogue files write it ("particle.smoke2").
bool IsEffectTypeName(std::string_view text)
{
    const size_t dot = text.find('.');
    if (dot == std::string_view::npos || dot + 1 == text.size())
    {
        return false;
    }
    const std::string_view kind = text.substr(0, dot);
    const std::string_view name = text.substr(dot + 1);
    const bool knownKind = std::ranges::any_of(Data::Effects::EffectKinds, [kind](Data::Effects::EffectKind k)
                                               { return Data::Effects::GetEffectKindName(k) == kind; });
    return knownKind && std::isalpha(static_cast<unsigned char>(name.front())) != 0 &&
           std::ranges::all_of(name, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; });
}

// A model's file without its extension: "Skill/spear01".
bool IsModelPath(std::string_view path)
{
    return IsDataPath(path) && path.find('.') == std::string_view::npos;
}

// A texture's file with the extension of an image the game loads: "Effect/flare01.jpg".
bool IsTexturePath(std::string_view path)
{
    static constexpr std::string_view Extensions[] = {".jpg", ".tga", ".png", ".ozj", ".ozt"};
    if (!IsDataPath(path))
    {
        return false;
    }
    const size_t dot = path.find_last_of('.');
    if (dot == std::string_view::npos || path.find('.') != dot)
    {
        return false;
    }
    std::string extension(path.substr(dot));
    std::ranges::transform(extension, extension.begin(),
                           [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return std::ranges::find(Extensions, extension) != std::end(Extensions);
}

bool ReadString(Reader& reader, const OrderedJson& json, const std::string& field, const char* what, std::string& out)
{
    if (!json.is_string() || json.get<std::string>().empty())
    {
        reader.Fatal(field, std::string("must be ") + what);
        return false;
    }
    out = json.get<std::string>();
    return true;
}

bool ReadArg(Reader& reader, const OrderedJson& json, const std::string& field, const ParamSpec& spec, Arg& arg)
{
    switch (spec.kind)
    {
    case ArgKind::Value:
    {
        Value value;
        if (!ReadValue(reader, json, field, spec, value))
            return false;
        arg = std::move(value);
        return true;
    }
    case ArgKind::Duration:
    {
        Duration duration;
        if (!ReadDuration(reader, json, field, duration))
            return false;
        arg = duration;
        return true;
    }
    case ArgKind::Rate:
    {
        Rate rate;
        if (!ReadRate(reader, json, field, rate))
            return false;
        arg = rate;
        return true;
    }
    case ArgKind::Count:
    {
        long long count = 0;
        const long long low = spec.min ? static_cast<long long>(*spec.min) : 0;
        const long long high = spec.max ? static_cast<long long>(*spec.max) : 1000000;
        if (!json.is_number_integer() || !Json::ReadWholeNumber(json, count) || count < low || count > high)
        {
            reader.Fatal(field, "must be a whole number from " + std::to_string(low) + " to " + std::to_string(high));
            return false;
        }
        arg = count;
        return true;
    }
    case ArgKind::Bool:
        if (!json.is_boolean())
        {
            reader.Fatal(field, "must be true or false");
            return false;
        }
        arg = json.get<bool>();
        return true;
    case ArgKind::Choice:
    {
        if (!json.is_string() || std::ranges::find(spec.choices, json.get<std::string>()) == spec.choices.end())
        {
            std::string list;
            for (const std::string& option : spec.choices)
                list += (list.empty() ? "\"" : ", \"") + option + "\"";
            reader.Fatal(field, "must be one of " + list);
            return false;
        }
        arg = json.get<std::string>();
        return true;
    }
    case ArgKind::Texture:
        if (!json.is_string() || !IsTexturePath(json.get<std::string>()))
        {
            reader.Fatal(field, "must be an image file below Data/ with its extension, as \"Effect/flare01.jpg\"");
            return false;
        }
        arg = json.get<std::string>();
        return true;
    case ArgKind::Model:
        if (!json.is_string() || !IsModelPath(json.get<std::string>()))
        {
            reader.Fatal(field, "must be a model file below Data/ without its extension, as \"Skill/spear01\"");
            return false;
        }
        arg = json.get<std::string>();
        return true;
    case ArgKind::Sound:
    case ArgKind::System:
    case ArgKind::Hook:
    {
        std::string text;
        const char* what = spec.kind == ArgKind::Sound    ? "a sound id of Data/Audio/SoundFiles.json"
                           : spec.kind == ArgKind::System ? "the name of an effect system"
                                                          : "the name of a hook";
        if (!ReadString(reader, json, field, what, text))
            return false;
        if (spec.kind == ArgKind::System && !IsDottedName(text))
        {
            reader.Fatal(field, "is not a system name (dot-separated words, as \"skill.deathStab.cast\")");
            return false;
        }
        arg = std::move(text);
        return true;
    }
    case ArgKind::EffectType:
    {
        std::string text;
        if (!ReadString(reader, json, field, "an effect type as \"<kind>.<name>\"", text))
            return false;
        if (!IsEffectTypeName(text))
        {
            reader.Fatal(field, "is not an effect type (\"effect\", \"particle\", \"joint\" or \"sprite\", a dot "
                                "and the type's name in its catalogue, as \"particle.smoke2\")");
            return false;
        }
        arg = std::move(text);
        return true;
    }
    case ArgKind::AttachPoint:
        if (json.is_string() && !json.get<std::string>().empty())
        {
            arg = json.get<std::string>();
            return true;
        }
        [[fallthrough]];
    case ArgKind::Object:
    {
        ParameterRef ref;
        if (!ReadParameterRef(reader, json, field, ref))
            return false;
        arg = std::move(ref);
        return true;
    }
    }
    return false;
}

bool ReadModuleUse(Reader& reader, const OrderedJson& json, const std::string& field, Stage stage, ModuleUse& use)
{
    const char* key = stage == Stage::Render ? "renderer" : "module";
    if (!json.is_object() || !json.contains(key) || !json[key].is_string())
    {
        reader.Fatal(field, std::string("must be an object with \"") + key + "\"");
        return false;
    }
    use.module = json[key].get<std::string>();
    const ModuleSpec* spec = reader.modules() ? reader.modules()(use.module) : nullptr;
    if (spec == nullptr)
    {
        reader.Fatal(field + "." + key, "no " + std::string(key) + " named \"" + use.module + "\"");
        return false;
    }
    if (spec->stage != stage)
    {
        reader.Fatal(field + "." + key, "\"" + use.module + "\" does not belong in this list");
        return false;
    }
    Json::KeySet known{key};
    use.args.assign(spec->params.size(), std::monostate{});
    for (size_t i = 0; i < spec->params.size(); ++i)
    {
        const ParamSpec& param = spec->params[i];
        known.insert(param.name);
        const auto found = json.find(param.name);
        if (found == json.end())
        {
            if (param.required)
            {
                reader.Fatal(field + "." + param.name, "is required by \"" + use.module + "\"");
                return false;
            }
            continue;
        }
        if (!ReadArg(reader, *found, field + "." + param.name, param, use.args[i]))
        {
            return false;
        }
    }
    reader.Known(json, known, field + ".");
    return true;
}

bool ReadModuleList(Reader& reader, const OrderedJson& json, const std::string& field, Stage stage,
                    std::vector<ModuleUse>& uses)
{
    if (!json.is_array())
    {
        reader.Fatal(field, "must be a list");
        return false;
    }
    for (size_t i = 0; i < json.size(); ++i)
    {
        ModuleUse use;
        if (!ReadModuleUse(reader, json[i], field + "[" + std::to_string(i) + "]", stage, use))
        {
            return false;
        }
        uses.push_back(std::move(use));
    }
    return true;
}

bool ReadEvents(Reader& reader, const OrderedJson& json, const std::string& field, bool ofEmitter,
                std::vector<EventHandler>& events)
{
    static const std::map<std::string, EventKind, std::less<>> SystemEvents = {{"systemStart", EventKind::SystemStart},
                                                                               {"systemEnd", EventKind::SystemEnd}};
    static const std::map<std::string, EventKind, std::less<>> ElementEvents = {{"born", EventKind::Born},
                                                                                {"died", EventKind::Died},
                                                                                {"hitGround", EventKind::HitGround},
                                                                                {"ownerGone", EventKind::OwnerGone}};
    const auto& kinds = ofEmitter ? ElementEvents : SystemEvents;
    if (!json.is_array())
    {
        reader.Fatal(field, "must be a list");
        return false;
    }
    for (size_t i = 0; i < json.size(); ++i)
    {
        const std::string itemField = field + "[" + std::to_string(i) + "]";
        const OrderedJson& item = json[i];
        const auto kind = item.is_object() && item.contains("on") && item["on"].is_string()
                              ? kinds.find(item["on"].get<std::string>())
                              : kinds.end();
        if (kind == kinds.end())
        {
            std::string list;
            for (const auto& entry : kinds)
                list += (list.empty() ? "\"" : ", \"") + entry.first + "\"";
            reader.Fatal(itemField + ".on", "must be one of " + list);
            return false;
        }
        reader.Known(item, {"on", "do"}, itemField + ".");
        EventHandler handler{kind->second, {}};
        if (!item.contains("do") ||
            !ReadModuleList(reader, item["do"], itemField + ".do", Stage::Event, handler.actions))
        {
            if (!item.contains("do"))
                reader.Fatal(itemField + ".do", "is required");
            return false;
        }
        events.push_back(std::move(handler));
    }
    return true;
}

bool ReadParameters(Reader& reader, const OrderedJson& json, std::vector<ParameterDecl>& parameters)
{
    static const std::map<std::string, ParameterType, std::less<>> Types = {{"number", ParameterType::Number},
                                                                            {"vector", ParameterType::Vector},
                                                                            {"color", ParameterType::Color},
                                                                            {"object", ParameterType::Object},
                                                                            {"attachPoint", ParameterType::AttachPoint},
                                                                            {"texture", ParameterType::Texture},
                                                                            {"model", ParameterType::Model},
                                                                            {"sound", ParameterType::Sound},
                                                                            {"bool", ParameterType::Bool}};
    if (!json.is_object())
    {
        reader.Fatal("parameters", "must be an object of parameters by name");
        return false;
    }
    for (const auto& [name, decl] : json.items())
    {
        const std::string field = "parameters." + name;
        if (!IsDottedName(name) || name.find('.') != std::string::npos)
        {
            reader.Fatal(field, "a parameter name is one word starting with a lower-case letter");
            return false;
        }
        const auto type = decl.is_object() && decl.contains("type") && decl["type"].is_string()
                              ? Types.find(decl["type"].get<std::string>())
                              : Types.end();
        if (type == Types.end())
        {
            reader.Fatal(field + ".type", "must be one of \"number\", \"vector\", \"color\", \"object\", "
                                          "\"attachPoint\", \"asset\", \"sound\", \"bool\"");
            return false;
        }
        reader.Known(decl, {"type", "default"}, field + ".");
        ParameterDecl parameter{name, type->second, std::monostate{}};
        if (decl.contains("default"))
        {
            ParamSpec spec;
            spec.name = "default";
            switch (parameter.type)
            {
            case ParameterType::Number:
                break;
            case ParameterType::Vector:
                spec.size = ValueSize::Vector3;
                break;
            case ParameterType::Color:
                spec.size = ValueSize::Vector4;
                break;
            case ParameterType::Object:
                reader.Fatal(field + ".default", "an object parameter has no default: the cue or the code gives it");
                return false;
            case ParameterType::AttachPoint:
            {
                std::string point;
                if (!ReadString(reader, decl["default"], field + ".default", "an attach point or bone name", point))
                    return false;
                parameter.defaultValue = point;
                parameters.push_back(std::move(parameter));
                continue;
            }
            case ParameterType::Sound:
                spec.kind = ArgKind::Sound;
                break;
            case ParameterType::Texture:
                spec.kind = ArgKind::Texture;
                break;
            case ParameterType::Model:
                spec.kind = ArgKind::Model;
                break;
            case ParameterType::Bool:
                spec.kind = ArgKind::Bool;
                break;
            }
            if (!ReadArg(reader, decl["default"], field + ".default", spec, parameter.defaultValue))
            {
                return false;
            }
            if (const Value* value = std::get_if<Value>(&parameter.defaultValue);
                value != nullptr && !std::holds_alternative<Constant>(value->form))
            {
                reader.Fatal(field + ".default", "a default is a constant");
                return false;
            }
        }
        parameters.push_back(std::move(parameter));
    }
    return true;
}

// Which parameter types a reference from a module argument may name.
bool Accepts(const ParamSpec& spec, ParameterType type)
{
    switch (spec.kind)
    {
    case ArgKind::Value:
        return spec.size == ValueSize::Scalar ? type == ParameterType::Number
                                              : type == ParameterType::Vector || type == ParameterType::Color;
    case ArgKind::AttachPoint:
        return type == ParameterType::AttachPoint;
    case ArgKind::Object:
        return type == ParameterType::Object;
    default:
        return false;
    }
}

// Points every parameter reference of the uses at its parameter, checking that it exists and fits.
bool ResolveReferences(Reader& reader, std::vector<ModuleUse>& uses, const std::string& field,
                       const std::vector<ParameterDecl>& parameters)
{
    for (size_t u = 0; u < uses.size(); ++u)
    {
        ModuleUse& use = uses[u];
        const ModuleSpec* spec = reader.modules()(use.module);
        for (size_t a = 0; a < use.args.size(); ++a)
        {
            ParameterRef* ref = std::get_if<ParameterRef>(&use.args[a]);
            if (Value* value = std::get_if<Value>(&use.args[a]); value != nullptr)
                ref = std::get_if<ParameterRef>(&value->form);
            if (ref == nullptr)
                continue;
            const std::string argField = field + "[" + std::to_string(u) + "]." + spec->params[a].name;
            const auto found = std::ranges::find(parameters, ref->name, &ParameterDecl::name);
            if (found == parameters.end())
            {
                reader.Fatal(argField, "the system has no parameter \"" + ref->name + "\"");
                return false;
            }
            if (!Accepts(spec->params[a], found->type))
            {
                reader.Fatal(argField, "parameter \"" + ref->name + "\" is of the wrong type here");
                return false;
            }
            ref->index = static_cast<int>(found - parameters.begin());
        }
    }
    return true;
}

bool ReadEmitter(Reader& reader, const OrderedJson& json, const std::string& field, EmitterAsset& emitter)
{
    if (!json.is_object() || !json.contains("name") || !json["name"].is_string() ||
        !IsDottedName(json["name"].get<std::string>()))
    {
        reader.Fatal(field + ".name", "an emitter has a name: one or more dot-separated words");
        return false;
    }
    emitter.name = json["name"].get<std::string>();
    const std::string prefix = "emitters[" + emitter.name + "]";
    reader.Known(json, {"name", "capacity", "space", "spawn", "initialize", "update", "renderers", "events"},
                 prefix + ".");
    if (!json.contains("capacity") ||
        !Json::ReadWholeNumberInRange(json["capacity"], prefix + ".capacity", 1, MaxCapacity, emitter.capacity,
                                      [&reader](const std::string& f, const std::string& m) { reader.Fatal(f, m); }))
    {
        if (!json.contains("capacity"))
            reader.Fatal(prefix + ".capacity", "is required: how many elements the emitter holds at most");
        return false;
    }
    if (json.contains("space"))
    {
        const std::string space = json["space"].is_string() ? json["space"].get<std::string>() : "";
        if (space != "world" && space != "owner")
        {
            reader.Fatal(prefix + ".space", "must be \"world\" or \"owner\"");
            return false;
        }
        emitter.space = space == "owner" ? Space::Owner : Space::World;
    }
    const std::pair<const char*, std::pair<Stage, std::vector<ModuleUse>*>> lists[] = {
        {"spawn", {Stage::Spawn, &emitter.spawn}},
        {"initialize", {Stage::Initialize, &emitter.initialize}},
        {"update", {Stage::Update, &emitter.update}},
        {"renderers", {Stage::Render, &emitter.renderers}},
    };
    for (const auto& [key, target] : lists)
    {
        if (json.contains(key) && !ReadModuleList(reader, json[key], prefix + "." + key, target.first, *target.second))
        {
            return false;
        }
    }
    if (emitter.spawn.empty())
    {
        reader.Fatal(prefix + ".spawn", "an emitter needs a spawn module, or it never makes an element");
        return false;
    }
    if (emitter.renderers.empty())
    {
        reader.Warn(prefix + ".renderers", "no renderer: the emitter's elements are never seen");
    }
    return !json.contains("events") || ReadEvents(reader, json["events"], prefix + ".events", true, emitter.events);
}

bool ReadBudget(Reader& reader, const OrderedJson& json, Budget& budget)
{
    if (!json.is_object())
    {
        reader.Fatal("budget", "must be an object");
        return false;
    }
    reader.Known(json, {"maxInstances", "cullDistance", "quality"}, "budget.");
    const auto fatal = [&reader](const std::string& f, const std::string& m) { reader.Fatal(f, m); };
    if (json.contains("maxInstances") && !Json::ReadWholeNumberInRange(json["maxInstances"], "budget.maxInstances", 1,
                                                                       100000, budget.maxInstances, fatal))
    {
        return false;
    }
    if (json.contains("cullDistance") &&
        (!ReadNumberOf(json["cullDistance"], budget.cullDistance) || budget.cullDistance < 0.f))
    {
        reader.Fatal("budget.cullDistance", "must be a distance in world units, not negative");
        return false;
    }
    if (json.contains("quality"))
    {
        const OrderedJson& quality = json["quality"];
        reader.Known(quality, {"classic", "enhanced", "web"}, "budget.quality.");
        const std::pair<const char*, float*> tiers[] = {
            {"classic", &budget.classicScale}, {"enhanced", &budget.enhancedScale}, {"web", &budget.webScale}};
        for (const auto& [tier, scale] : tiers)
        {
            if (quality.contains(tier) && (!ReadNumberOf(quality[tier], *scale) || *scale < 0.f || *scale > 4.f))
            {
                reader.Fatal(std::string("budget.quality.") + tier, "must be a spawn scale from 0 to 4");
                return false;
            }
        }
    }
    return true;
}

// The systems a system names (its spawned systems), to check they exist.
void CollectSystemNames(const std::vector<ModuleUse>& uses, std::set<std::string>& names, const ModuleLookup& modules)
{
    for (const ModuleUse& use : uses)
    {
        const ModuleSpec* spec = modules(use.module);
        for (size_t i = 0; spec != nullptr && i < use.args.size(); ++i)
        {
            if (spec->params[i].kind == ArgKind::System)
                if (const std::string* name = std::get_if<std::string>(&use.args[i]))
                    names.insert(*name);
        }
    }
}

std::set<std::string> NamedSystems(const SystemAsset& system, const ModuleLookup& modules)
{
    std::set<std::string> names;
    for (const EventHandler& handler : system.events)
        CollectSystemNames(handler.actions, names, modules);
    for (const EmitterAsset& emitter : system.emitters)
    {
        CollectSystemNames(emitter.spawn, names, modules);
        CollectSystemNames(emitter.initialize, names, modules);
        CollectSystemNames(emitter.update, names, modules);
        for (const EventHandler& handler : emitter.events)
            CollectSystemNames(handler.actions, names, modules);
    }
    return names;
}
} // namespace

bool IsDottedName(std::string_view name)
{
    bool wordStart = true;
    for (const char c : name)
    {
        if (wordStart)
        {
            if (std::islower(static_cast<unsigned char>(c)) == 0)
                return false;
            wordStart = false;
        }
        else if (c == '.')
        {
            wordStart = true;
        }
        else if (std::isalnum(static_cast<unsigned char>(c)) == 0)
        {
            return false;
        }
    }
    return !name.empty() && !wordStart;
}

const SystemAsset* SystemLibrary::Find(std::string_view name) const
{
    const auto found = std::ranges::find(systems, name, &SystemAsset::name);
    return found == systems.end() ? nullptr : &*found;
}

Json::OrderedJson ApplyExtends(const Json::OrderedJson& parent, const Json::OrderedJson& child)
{
    OrderedJson merged = parent;
    for (const auto& [key, value] : child.items())
    {
        if (key == "parameters" && merged.contains(key) && merged[key].is_object() && value.is_object())
        {
            for (const auto& [name, decl] : value.items())
                merged[key][name] = decl;
        }
        else if (key == "emitters" && merged.contains(key) && merged[key].is_array() && value.is_array())
        {
            for (const OrderedJson& emitter : value)
            {
                const auto same = std::ranges::find_if(
                    merged[key], [&emitter](const OrderedJson& e)
                    { return e.contains("name") && emitter.contains("name") && e["name"] == emitter["name"]; });
                if (same == merged[key].end())
                {
                    merged[key].push_back(emitter);
                    continue;
                }
                for (const auto& [field, fieldValue] : emitter.items())
                    (*same)[field] = fieldValue;
            }
        }
        else
        {
            merged[key] = value;
        }
    }
    merged.erase("extends");
    return merged;
}

bool ReadSystemJson(const Json::OrderedJson& json, const std::string& name, const std::string& path,
                    const ModuleLookup& modules, SystemAsset& system, std::vector<Items::ItemDataIssue>& issues)
{
    Reader reader(path, modules, issues);
    if (!json.is_object())
    {
        reader.Fatal("", "a system file is a JSON object");
        return false;
    }
    reader.Known(json, {"formatVersion", "name", "extends", "parameters", "duration", "emitters", "events", "budget"},
                 "");
    if (!json.contains("formatVersion") || json["formatVersion"] != SystemFormatVersion)
    {
        reader.Fatal("formatVersion", "must be " + std::to_string(SystemFormatVersion));
        return false;
    }
    if (!json.contains("name") || json["name"] != name)
    {
        reader.Fatal("name", "must be \"" + name + "\", the file's name");
        return false;
    }
    system.name = name;
    if (json.contains("parameters") && !ReadParameters(reader, json["parameters"], system.parameters))
    {
        return false;
    }
    if (json.contains("duration"))
    {
        Duration duration;
        if (!ReadDuration(reader, json["duration"], "duration", duration))
            return false;
        system.duration = duration;
    }
    if (json.contains("emitters"))
    {
        if (!json["emitters"].is_array())
        {
            reader.Fatal("emitters", "must be a list");
            return false;
        }
        for (size_t i = 0; i < json["emitters"].size(); ++i)
        {
            EmitterAsset emitter;
            if (!ReadEmitter(reader, json["emitters"][i], "emitters[" + std::to_string(i) + "]", emitter))
                return false;
            if (std::ranges::find(system.emitters, emitter.name, &EmitterAsset::name) != system.emitters.end())
            {
                reader.Fatal("emitters[" + emitter.name + "]", "two emitters have this name");
                return false;
            }
            system.emitters.push_back(std::move(emitter));
        }
    }
    if (json.contains("events") && !ReadEvents(reader, json["events"], "events", false, system.events))
    {
        return false;
    }
    if (system.emitters.empty() && system.events.empty())
    {
        reader.Fatal("emitters", "a system needs an emitter or an event, or it does nothing");
        return false;
    }
    if (json.contains("budget") && !ReadBudget(reader, json["budget"], system.budget))
    {
        return false;
    }

    for (size_t i = 0; i < system.events.size(); ++i)
        if (!ResolveReferences(reader, system.events[i].actions, "events[" + std::to_string(i) + "].do",
                               system.parameters))
            return false;
    for (EmitterAsset& emitter : system.emitters)
    {
        const std::string prefix = "emitters[" + emitter.name + "].";
        if (!ResolveReferences(reader, emitter.spawn, prefix + "spawn", system.parameters) ||
            !ResolveReferences(reader, emitter.initialize, prefix + "initialize", system.parameters) ||
            !ResolveReferences(reader, emitter.update, prefix + "update", system.parameters) ||
            !ResolveReferences(reader, emitter.renderers, prefix + "renderers", system.parameters))
            return false;
        for (size_t i = 0; i < emitter.events.size(); ++i)
            if (!ResolveReferences(reader, emitter.events[i].actions, prefix + "events[" + std::to_string(i) + "].do",
                                   system.parameters))
                return false;
    }
    return !reader.fatal;
}

SystemLibrary LoadSystems(std::span<const SystemSource> sources, const ModuleLookup& modules)
{
    SystemLibrary library;
    const auto fatal = [&library](const std::string& path, const std::string& field, const std::string& message)
    {
        library.issues.push_back(
            {ItemDataIssueSeverity::Fatal, path, ItemDataIssue::NoItem, ItemDataIssue::NoItem, field, message});
    };

    // The last source of a name wins: the override folder comes after the shipped files.
    std::map<std::string, const SystemSource*> byName;
    for (const SystemSource& source : sources)
    {
        if (!IsDottedName(source.name))
        {
            fatal(source.path, "", "\"" + source.name + "\" is not a system name (dot-separated words)");
            continue;
        }
        byName[source.name] = &source;
    }

    std::map<std::string, OrderedJson> parsed;
    for (const auto& [name, source] : byName)
    {
        OrderedJson json = OrderedJson::parse(source->text, nullptr, false);
        if (json.is_discarded())
        {
            fatal(source->path, "", "is not valid JSON");
            continue;
        }
        parsed.emplace(name, std::move(json));
    }

    // Applies `extends` chains, parents first; a chain that loops or names a missing system is fatal.
    std::map<std::string, OrderedJson> resolved;
    std::set<std::string> failed;
    std::function<const OrderedJson*(const std::string&, std::set<std::string>&)> resolve =
        [&](const std::string& name, std::set<std::string>& visiting) -> const OrderedJson*
    {
        if (const auto done = resolved.find(name); done != resolved.end())
            return &done->second;
        const auto own = parsed.find(name);
        if (own == parsed.end() || failed.contains(name))
            return nullptr;
        const OrderedJson& json = own->second;
        if (!json.is_object() || !json.contains("extends"))
            return &resolved.emplace(name, json).first->second;
        const std::string path = byName.at(name)->path;
        if (!json["extends"].is_string())
        {
            fatal(path, "extends", "must be the name of a system");
            failed.insert(name);
            return nullptr;
        }
        const std::string parent = json["extends"].get<std::string>();
        if (!visiting.insert(name).second)
        {
            fatal(path, "extends", "the systems extend each other in a loop");
            failed.insert(name);
            return nullptr;
        }
        const OrderedJson* parentJson = resolve(parent, visiting);
        visiting.erase(name);
        if (parentJson == nullptr)
        {
            fatal(path, "extends", "no usable system named \"" + parent + "\"");
            failed.insert(name);
            return nullptr;
        }
        OrderedJson merged = ApplyExtends(*parentJson, json);
        merged["name"] = name;
        return &resolved.emplace(name, std::move(merged)).first->second;
    };

    for (const auto& [name, json] : parsed)
    {
        std::set<std::string> visiting;
        const OrderedJson* merged = resolve(name, visiting);
        if (merged == nullptr)
            continue;
        SystemAsset system;
        if (ReadSystemJson(*merged, name, byName.at(name)->path, modules, system, library.issues))
        {
            if (json.contains("extends") && json["extends"].is_string())
                system.extends = json["extends"].get<std::string>();
            library.systems.push_back(std::move(system));
        }
    }

    // A system that names a system the library lacks spawns nothing there: an error, not fatal, so the rest plays.
    for (const SystemAsset& system : library.systems)
    {
        for (const std::string& named : NamedSystems(system, modules))
        {
            if (library.Find(named) == nullptr)
            {
                library.issues.push_back({ItemDataIssueSeverity::Error, byName.at(system.name)->path,
                                          ItemDataIssue::NoItem, ItemDataIssue::NoItem, "",
                                          "names the system \"" + named + "\", which is missing"});
            }
        }
    }
    return library;
}
} // namespace Data::Effects::Systems
