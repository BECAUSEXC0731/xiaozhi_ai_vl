#ifndef _VISION_PROTOCOL_H_
#define _VISION_PROTOCOL_H_

#include <string>
#include <vector>
#include <functional>

class VisionProtocol {
public:
    VisionProtocol();
    ~VisionProtocol();

    void SetVisionApiUrl(const std::string& url);
    void SetApiKey(const std::string& api_key);
    void SetModelName(const std::string& model_name);
    void SetSystemPrompt(const std::string& prompt);
    void SetUserPrompt(const std::string& prompt);

    // 异步发送图片到视觉 API，结果通过 callback 返回
    // callback(success, response_text)
    void AnalyzeImage(const std::vector<uint8_t>& jpeg_data,
                      std::function<void(bool, const std::string&)> callback);

private:
    std::string vision_api_url_;
    std::string api_key_;
    std::string model_name_ = "qwen-vl-chat";
    std::string system_prompt_ = "你是一个AI视觉助手，请用中文简洁地描述图片内容。";
    std::string user_prompt_ = "请描述这张图片中你看到了什么？";

    std::string Base64Encode(const uint8_t* data, size_t len);
    std::string BuildVisionRequest(const std::string& base64_image);
    bool HttpPost(const std::string& url, const std::string& body, std::string& response);
};

#endif
