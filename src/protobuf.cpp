#include <darmok/expected.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>

#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <ios>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <google/protobuf/descriptor.h>
#include <google/protobuf/util/json_util.h>
#include <google/protobuf/dynamic_message.h>
#include <magic_enum/magic_enum.hpp>
#include <nlohmann/json_fwd.hpp>


namespace darmok
{
    namespace protobuf
    {
        Format getPathFormat(const std::filesystem::path& path) noexcept
        {
            if(path.extension() == ".json")
            {
                return Format::Json;
            }
            if(path.extension() == ".xml")
            {
                return Format::Json;
            }
            return Format::Binary;
        }

        std::string_view getExtension(Format format) noexcept
        {
            if(format == Format::Json)
            {
                return ".json";
            }
            return ".pb";
        }

        std::optional<Format> getFormat(std::string_view name) noexcept
        {
            return magic_enum::enum_cast<Format>(name);
        }

        std::size_t getHash(const Message& msg) noexcept
        {
            // TODO: better algorithm
            return std::hash<std::string>{}(msg.SerializeAsString());
        }

        const bgfx::Memory* copyMem(const std::string& data) noexcept
        {
            return bgfx::copy(data.data(), static_cast<uint32_t>(data.size()));
        }

        const bgfx::Memory* refMem(const std::string& data) noexcept
        {
            return bgfx::makeRef(data.data(), static_cast<uint32_t>(data.size()));
        }

        std::pair<std::ifstream, Format> createInputStream(const std::filesystem::path& path) noexcept
        {
            auto const format = getPathFormat(path);
            return {createInputStream(path, format), format};
        }

        std::ifstream createInputStream(const std::filesystem::path& path, Format format) noexcept
        {
            std::ios_base::openmode mode = std::ios::in;
            if(format == Format::Binary)
            {
                mode |= std::ios::binary;
            }
            return std::ifstream{path, mode};
        }

        std::pair<std::ofstream, Format> createOutputStream(const std::filesystem::path& path) noexcept
        {
            auto const format = getPathFormat(path);
            return {createOutputStream(path, format), format};
        }

        static std::ios_base::openmode getOutputStreamMode(Format format) noexcept
        {
            if(format == Format::Binary)
            {
                return std::ios::binary;
            }
            return std::ios::out;
        }

        std::ofstream createOutputStream(const std::filesystem::path& path, Format format) noexcept
        {
            return std::ofstream{path, getOutputStreamMode(format)};
        }

        expected<void, std::string> read(Message& msg, const std::filesystem::path& path) noexcept
        {
            auto [input, format] = createInputStream(path);
            return read(msg, input, format);
        }

        expected<void, std::string> read(Message& msg, std::istream& input, Format format) noexcept
        {
            if(!input)
            {
                return unexpected{"could not create input stream"};
            }
            if(format == Format::Json)
            {
                return readJson(msg, input);
            }
            if(!msg.ParseFromIstream(&input))
            {
                return unexpected{"failed to parse from binary file"};
            }
            return {};
        }

        expected<void, std::string> readJson(Message& msg, std::istream& input) noexcept
        {
            auto readResult = StreamUtils::readString(input);
            if(!readResult)
            {
                return unexpected{readResult.error()};
            }
            auto const status = google::protobuf::util::JsonStringToMessage(*readResult, &msg);
            if(!status.ok())
            {
                return unexpected{"got protobuf error status " + status.ToString()};
            }
            return {};
        }

        expected<void, std::string> readJson(Message& msg, const nlohmann::json& json) noexcept
        {
            const auto* desc = msg.GetDescriptor();

            for(int i = 0; i < desc->field_count(); ++i)
            {
                const auto* field = desc->field(i);
                if(field == nullptr)
                {
                    continue;
                }
                auto result = readJson(msg, *field, json);
                if(!result)
                {
                    return result;
                }
            }
            return {};
        }

        static expected<void, std::string> readJsonField(Message& msg, const FieldDescriptor& field, const nlohmann::json& json);

        expected<void, std::string> readJson(Message& msg, const FieldDescriptor& field, const nlohmann::json& json) noexcept
        {
            // the json conversions throw on mismatched types, that must not terminate the app
            auto result = catchExceptions([&] -> expected<void, std::string>
            {
                return readJsonField(msg, field, json);
            });
            if(!result)
            {
                return prefixError("reading json field " + std::string{field.name()}, result.error());
            }
            return {};
        }

        static expected<void, std::string> readJsonField(Message& msg, const FieldDescriptor& field, const nlohmann::json& json)
        {
            const auto& name = field.name();
            auto const itr = json.find(name);
            if(itr == json.end())
            {
                return {};
            }
            const auto& jsonVal = *itr;
            const auto* desc = msg.GetDescriptor();
            const auto* refl = msg.GetReflection();

            if(jsonVal.is_null())
            {
                refl->ClearField(&msg, &field);
                return {};
            }

            // maps are repeated fields too
            if(field.is_repeated() && !field.is_map())
            {
                for(const auto& jsonElm : jsonVal)
                {
                    switch(field.cpp_type())
                    {
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                        refl->AddInt32(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                        refl->AddInt64(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                        refl->AddUInt32(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                        refl->AddUInt64(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
                        refl->AddDouble(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
                        refl->AddFloat(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                        refl->AddBool(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
                        refl->AddEnumValue(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                        refl->AddString(&msg, &field, jsonElm);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
                        auto result = readJson(*refl->AddMessage(&msg, &field), jsonElm);
                        if(!result)
                        {
                            return unexpected{result.error()};
                        }
                        break;
                    }
                }
            }
            else if(field.is_map())
            {
                for(const auto& [jsonKey, jsonMapVal] : jsonVal.items())
                {
                    auto* entry = refl->AddMessage(&msg, &field);
                    const auto* entryRefl = entry->GetReflection();
                    const auto* entryDesc = entry->GetDescriptor();
                    const auto* keyField = entryDesc->map_key();
                    const auto* valField = entryDesc->map_value();
                    switch(keyField->cpp_type())
                    {
                    case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                        entryRefl->SetString(entry, keyField, jsonKey);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                        entryRefl->SetInt32(entry, keyField, std::stoi(jsonKey));
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                        entryRefl->SetInt64(entry, keyField, std::stoll(jsonKey));
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                        entryRefl->SetUInt32(entry, keyField, static_cast<uint32_t>(std::stoul(jsonKey)));
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                        entryRefl->SetUInt64(entry, keyField, std::stoull(jsonKey));
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                        entryRefl->SetBool(entry, keyField, jsonKey == "true");
                        break;
                    default:
                        return unexpected{"unsupported map key type in " + std::string{name}};
                    }
                    nlohmann::json valJson;
                    valJson[std::string{valField->name()}] = jsonMapVal;
                    auto result = readJson(*entry, *valField, valJson);
                    if(!result)
                    {
                        return unexpected{result.error()};
                    }
                }
            }
            else
            {
                switch(field.cpp_type())
                {
                case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                    refl->SetInt32(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                    refl->SetInt64(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                    refl->SetUInt32(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                    refl->SetUInt64(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
                    refl->SetDouble(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
                    refl->SetFloat(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                    refl->SetBool(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
                    refl->SetEnumValue(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                    refl->SetString(&msg, &field, jsonVal);
                    break;
                case google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
                    auto result = readJson(*refl->MutableMessage(&msg, &field), jsonVal);
                    if(!result)
                    {
                        return unexpected{result.error()};
                    }
                    break;
                }
            }
            return {};
        }

        expected<void, std::string> write(const Message& msg, const std::filesystem::path& path) noexcept
        {
            auto [output, format] = createOutputStream(path);
            return write(msg, output, format);
        }

        expected<void, std::string> write(const Message& msg, std::ostream& output, Format format) noexcept
        {
            if(!output)
            {
                return unexpected{"could not create output stream"};
            }
            if(format == Format::Json)
            {
                return writeJson(msg, output);
            }
            if(!msg.SerializeToOstream(&output))
            {
                return unexpected{"failed to serialize to binary file"};
            }
            return {};
        }

        expected<void, std::string> writeJson(const Message& msg, std::ostream& output) noexcept
        {
            return catchExceptions([&] -> expected<void, std::string>
            {
                google::protobuf::util::JsonPrintOptions options;
                options.add_whitespace = true;
                options.preserve_proto_field_names = true;

                std::string json;
                auto const status = google::protobuf::util::MessageToJsonString(msg, &json, options);
                if(!status.ok())
                {
                    return unexpected{"got protobuf error status " + status.ToString()};
                }

                output << json;
                return {};
            });
        }

        expected<void, std::string> writeJson(const Message& msg, nlohmann::json& json) noexcept
        {
            const auto* desc = msg.GetDescriptor();

            for(int i = 0; i < desc->field_count(); ++i)
            {
                const auto* field = desc->field(i);
                if(field == nullptr)
                {
                    continue;
                }
                auto result = writeJson(msg, *field, json);
                if(!result)
                {
                    return result;
                }
            }
            return {};
        }

        expected<void, std::string> writeJson(const Message& msg, const FieldDescriptor& field, nlohmann::json& json) noexcept
        {
            return catchExceptions([&] -> expected<void, std::string>
            {
                const auto& name = field.name();
                const auto* desc = msg.GetDescriptor();
                const auto* refl = msg.GetReflection();

                // HasField is only valid for singular fields, repeated ones are empty arrays
                if(!field.is_repeated() && !refl->HasField(msg, &field))
                {
                    json[name] = nullptr;
                    return {};
                }

                if(field.is_repeated() && !field.is_map())
                {
                    auto const size = refl->FieldSize(msg, &field);
                    auto jsonArray = nlohmann::json::array();
                    for(int i = 0; i < size; ++i)
                    {
                        switch(field.cpp_type())
                        {
                        case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                            jsonArray.push_back(refl->GetRepeatedInt32(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                            jsonArray.push_back(refl->GetRepeatedInt64(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                            jsonArray.push_back(refl->GetRepeatedUInt32(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                            jsonArray.push_back(refl->GetRepeatedUInt64(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
                            jsonArray.push_back(refl->GetRepeatedDouble(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
                            jsonArray.push_back(refl->GetRepeatedFloat(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                            jsonArray.push_back(refl->GetRepeatedBool(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
                            jsonArray.push_back(refl->GetRepeatedEnumValue(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                            jsonArray.push_back(refl->GetRepeatedString(msg, &field, i));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
                            auto& jsonObj = jsonArray.emplace_back();
                            auto result = writeJson(refl->GetRepeatedMessage(msg, &field, i), jsonObj);
                            if(!result)
                            {
                                return unexpected{result.error()};
                            }
                            break;
                        }
                    }
                    json[name] = jsonArray;
                }
                else if(field.is_map())
                {
                    auto const size = refl->FieldSize(msg, &field);
                    auto jsonObj = nlohmann::json::object();
                    for(int i = 0; i < size; ++i)
                    {
                        const auto& entry = refl->GetRepeatedMessage(msg, &field, i);
                        const auto* entryRefl = entry.GetReflection();
                        const auto* entryDesc = entry.GetDescriptor();
                        const auto* keyField = entryDesc->map_key();
                        const auto* valField = entryDesc->map_value();
                        std::string jsonKey;
                        switch(keyField->cpp_type())
                        {
                        case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                            jsonKey = entryRefl->GetString(entry, keyField);
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                            jsonKey = std::to_string(entryRefl->GetInt32(entry, keyField));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                            jsonKey = std::to_string(entryRefl->GetInt64(entry, keyField));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                            jsonKey = std::to_string(entryRefl->GetUInt32(entry, keyField));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                            jsonKey = std::to_string(entryRefl->GetUInt64(entry, keyField));
                            break;
                        case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                            jsonKey = entryRefl->GetBool(entry, keyField) ? "true" : "false";
                            break;
                        default:
                            return unexpected{"unsupported map key type in " + std::string{name}};
                        }
                        // the value is written as a field of the entry, then moved to its key
                        nlohmann::json valJson;
                        auto result = writeJson(entry, *valField, valJson);
                        if(!result)
                        {
                            return unexpected{result.error()};
                        }
                        jsonObj[jsonKey] = valJson[std::string{valField->name()}];
                    }
                    json[name] = jsonObj;
                }
                else
                {
                    switch(field.cpp_type())
                    {
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT32:
                        json[name] = refl->GetInt32(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_INT64:
                        json[name] = refl->GetInt64(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
                        json[name] = refl->GetUInt32(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
                        json[name] = refl->GetUInt64(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
                        json[name] = refl->GetDouble(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
                        json[name] = refl->GetFloat(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
                        json[name] = refl->GetBool(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
                        json[name] = refl->GetEnumValue(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_STRING:
                        json[name] = refl->GetString(msg, &field);
                        break;
                    case google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
                        auto result = writeJson(refl->GetMessage(msg, &field), json[name]);
                        if(!result)
                        {
                            return unexpected{result.error()};
                        }
                        break;
                    }
                }
                return {};
            });
        }

        static constexpr std::string_view typeUrlPrefix = "type.googleapis.com/";

        IdType getTypeId(const Message& msg) noexcept
        {
            return static_cast<IdType>(std::hash<std::string>{}(getFullName(msg)));
        }

        IdType getTypeId(const Descriptor& desc) noexcept
        {
            return static_cast<IdType>(std::hash<std::string_view>{}(desc.full_name()));
        }

        std::string getFullName(const Message& msg) noexcept
        {
            if(isAny(msg))
            {
                auto fullName = static_cast<const google::protobuf::Any&>(msg).type_url();
                if(fullName.starts_with(typeUrlPrefix))
                {
                    fullName = fullName.substr(typeUrlPrefix.size());
                }
                return fullName;
            }
            return std::string{msg.GetDescriptor()->full_name()};
        }

        std::string getTypeUrl(const Message& msg) noexcept
        {
            if(isAny(msg))
            {
                return static_cast<const google::protobuf::Any&>(msg).type_url();
            }
            return getTypeUrl(*msg.GetDescriptor());
        }

        std::string getTypeUrl(const Descriptor& desc) noexcept
        {
            return std::string{typeUrlPrefix} + std::string{desc.full_name()};
        }

        bool isAny(const Message& msg) noexcept
        {
            return msg.GetDescriptor()->full_name() == "google.protobuf.Any";
        }

        std::vector<std::string> getEnumValues(const google::protobuf::EnumDescriptor& enumDesc) noexcept
        {
            std::vector<std::string> values;
            auto const prefix = std::string{enumDesc.full_name()} + "_";
            values.reserve(enumDesc.value_count());
            for(int i = 0; i < enumDesc.value_count(); ++i)
            {
                auto value = std::string{enumDesc.value(i)->name()};
                if(value.starts_with(prefix))
                {
                    value = value.substr(prefix.size());
                }
                values.push_back(std::move(value));
            }
            return values;
        }

        [[nodiscard]] std::unique_ptr<google::protobuf::Message> createAnyMessage(const google::protobuf::Any& any) noexcept
        {
            const std::string typeName =
                any.type_url().substr(any.type_url().rfind('/') + 1);

            const auto* descriptor =
                google::protobuf::DescriptorPool::generated_pool()
                    ->FindMessageTypeByName(typeName);

            if(!descriptor)
            {
                return nullptr;
            }

            // Create an instance.
            static google::protobuf::DynamicMessageFactory factory;

            const auto* prototype = factory.GetPrototype(descriptor);

            if(!prototype)
            {
                return nullptr;
            }

            auto message = std::unique_ptr<google::protobuf::Message>(prototype->New());

            if(!any.UnpackTo(message.get()))
            {
                return nullptr;
            }

            return message;
        }

    } // namespace protobuf
} // namespace darmok

void to_json(nlohmann::json& json, const google::protobuf::Message& msg)
{
    auto result = darmok::protobuf::writeJson(msg, json);
    if(!result)
    {
        throw std::runtime_error{"failed to write json: " + result.error()};
    }
}

void from_json(const nlohmann::json& json, google::protobuf::Message& msg)
{
    auto result = darmok::protobuf::readJson(msg, json);
    if(!result)
    {
        throw std::runtime_error{"failed to read json: " + result.error()};
    }
}
