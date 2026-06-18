#ifndef _CAMERA_H_
#define _CAMERA_H_

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <esp_camera.h>

#include <string>
#include <vector>

class Camera {
public:
    Camera();
    ~Camera();

    bool Initialize();
    bool Capture(std::vector<uint8_t>& jpeg_data);
    bool IsInitialized() const { return initialized_; }

private:
    bool initialized_ = false;
    camera_fb_t* fb_ = nullptr;

    void SetupPins();
};

#endif // _CAMERA_H_
