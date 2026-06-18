#include "vision_protocol.h"
#include "board.h"

#include <esp_log.h>
#include <cJSON.h>
#include <cstring>

#define TAG "VisionProtocol"

VisionProtocol::VisionProtocol() {
}

VisionProtocol::~VisionProtocol() {
}

void VisionProtocol::SetVisionApiUrl(const std::string& url) {
    vision_api_url_ = url;
}

void VisionProtocol::SetApiKey(const std::string& api_key) {
    api_key_ = api_key;
}

void VisionProtocol::SetModelName(const std::string& model_name) {
    model_name_ = model_name;
}

void VisionProtocol::SetSystemPrompt(const std::string& prompt) {
    system_prompt_ = prompt;
}

void VisionProtocol::SetUserPrompt(const std::string& prompt) {
    user_prompt_ = prompt;
}

std::string VisionProtocol::Base64Encode(const uint8_t* data, size_t len) {
    static const char base64_table[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string encoded;
    encoded.reserve(((len + 2) / 3) * 4);

    for (size_t i = 0; i < len; i += 3) {
        uint32_t octet_a = i < len ? data[i] : 0;
        uint32_t octet_b = i + 1 < len ? data[i + 1] : 0;
        uint32_t octet_c = i + 2 < len ? data[i + 2] : 0;

        uint32_t triple = (octet_a << 16) + (octet_b << 8) + octet_c;

        encoded += base64_table[(triple >> 18) & 0x3F];
        encoded += base64_table[(triple >> 12) & 0x3F];
        encoded += (i + 1 < len) ? base64_table[(triple >> 6) & 0x3F] : '=';
        encoded += (i + 2 < len) ? base64_table[triple & 0x3F] : '=';
    }

    return encoded;
}

std::string VisionProtocol::BuildVisionRequest(const std::string& base64_image) {
    // 构建 OpenAI 兼容的 Vision API 请求体
    // 格式: data:image/jpeg;base64,<base64_data>
    std::string image_url = "data:image/jpeg;base64," + base64_image;

    cJSON* root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "model", model_name_.c_str());

    cJSON* messages = cJSON_AddArrayToObject(root, "messages");

    // System message
    cJSON* sys_msg = cJSON_CreateObject();
    cJSON_AddStringToObject(sys_msg, "role", "system");
    cJSON_AddStringToObject(sys_msg, "content", system_prompt_.c_str());
    cJSON_AddItemToArray(messages, sys_msg);

    // User message with image
    cJSON* user_msg = cJSON_CreateObject();
    cJSON_AddStringToObject(user_msg, "role", "user");

    cJSON* content = cJSON_AddArrayToObject(user_msg, "content");

    // Text part
    cJSON* text_part = cJSON_CreateObject();
    cJSON_AddStringToObject(text_part, "type", "text");
    cJSON_AddStringToObject(text_part, "text", user_prompt_.c_str());
    cJSON_AddItemToArray(content, text_part);

    // Image part
    cJSON* image_part = cJSON_CreateObject();
    cJSON_AddStringToObject(image_part, "type", "image_url");
    cJSON* image_url_obj = cJSON_CreateObject();
    cJSON_AddStringToObject(image_url_obj, "url", image_url.c_str());
    cJSON_AddItemToObject(image_part, "image_url", image_url_obj);
    cJSON_AddItemToArray(content, image_part);

    cJSON_AddItemToArray(messages, user_msg);

    cJSON_AddNumberToObject(root, "max_tokens", 512);
    cJSON_AddNumberToObject(root, "temperature", 0.7);

    char* json_str = cJSON_PrintUnformatted(root);
    std::string result(json_str);
    cJSON_free(json_str);
    cJSON_Delete(root);

    return result;
}

bool VisionProtocol::HttpPost(const std::string& url, const std::string& body, std::string& response) {
    ESP_LOGI(TAG, "[HTTP] POST to: %s (body=%zu bytes)", url.c_str(), body.length());

    auto http = Board::GetInstance().CreateHttp();
    http->SetHeader("Content-Type", "application/json");
    if (!api_key_.empty()) {
        http->SetHeader("Authorization", ("Bearer " + api_key_).c_str());
    }

    if (!http->Open("POST", url, body)) {
        ESP_LOGE(TAG, "[HTTP] Open failed");
        delete http;
        return false;
    }

    response = http->GetBody();
    http->Close();
    delete http;

    ESP_LOGI(TAG, "[HTTP] body(%zu): %.100s...",
             response.size(),
             response.empty() ? "(empty)" : response.c_str());

    if (response.empty()) {
        ESP_LOGE(TAG, "[HTTP] Empty response");
        return false;
    }

    // 检查是否是有效 JSON（status 可能为 0 但 body 可能包含错误）
    if (response.find("\"error\"") != std::string::npos) {
        ESP_LOGW(TAG, "[HTTP] Error in response: %.200s", response.c_str());
    }

    return true;
}

void VisionProtocol::AnalyzeImage(const std::vector<uint8_t>& jpeg_data,
                                   std::function<void(bool, const std::string&)> callback) {
    ESP_LOGI(TAG, "========== AnalyzeImage 开始 ==========");

    if (vision_api_url_.empty()) {
        ESP_LOGE(TAG, "[VISION] API URL 未设置！请在 menuconfig 中配置");
        if (callback) callback(false, "Vision API URL not configured");
        return;
    }
    ESP_LOGI(TAG, "[VISION] API URL: %s", vision_api_url_.c_str());
    ESP_LOGI(TAG, "[VISION] Model: %s", model_name_.c_str());

    if (jpeg_data.empty()) {
        ESP_LOGE(TAG, "[VISION] JPEG 数据为空！");
        if (callback) callback(false, "No image data");
        return;
    }
    ESP_LOGI(TAG, "[VISION] JPEG 大小: %zu bytes", jpeg_data.size());

    // Base64 编码
    ESP_LOGI(TAG, "[VISION] 开始 Base64 编码...");
    std::string base64 = Base64Encode(jpeg_data.data(), jpeg_data.size());
    ESP_LOGI(TAG, "[VISION] Base64 编码完成, 长度: %zu", base64.size());

    // 构建请求
    ESP_LOGI(TAG, "[VISION] 构建 JSON 请求体...");
    std::string request_body = BuildVisionRequest(base64);
    ESP_LOGI(TAG, "[VISION] 请求体大小: %zu bytes", request_body.size());

    // 发送 HTTP POST
    ESP_LOGI(TAG, "[VISION] 发送 HTTP POST 到: %s", vision_api_url_.c_str());
    std::string response;
    bool success = HttpPost(vision_api_url_, request_body, response);

    if (!success) {
        ESP_LOGE(TAG, "[VISION] HTTP POST 失败!");
        if (callback) callback(false, "Vision API request failed");
        return;
    }

    // 解析响应
    cJSON* root = cJSON_Parse(response.c_str());
    if (root == nullptr) {
        ESP_LOGE(TAG, "Failed to parse JSON response");
        if (callback) callback(false, "Failed to parse response");
        return;
    }

    std::string description;
    cJSON* choices = cJSON_GetObjectItem(root, "choices");
    if (choices != nullptr && cJSON_GetArraySize(choices) > 0) {
        cJSON* choice = cJSON_GetArrayItem(choices, 0);
        cJSON* message = cJSON_GetObjectItem(choice, "message");
        if (message != nullptr) {
            cJSON* content = cJSON_GetObjectItem(message, "content");
            if (content != nullptr && content->valuestring != nullptr) {
                description = content->valuestring;
            }
        }
    }

    cJSON_Delete(root);

    if (description.empty()) {
        ESP_LOGW(TAG, "No content in response");
        if (callback) callback(false, "No content in response");
        return;
    }

    ESP_LOGI(TAG, "Vision result: %s", description.c_str());
    if (callback) callback(true, description);
}
