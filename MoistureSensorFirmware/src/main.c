#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"

// Create a global handle for our data pipeline (Queue)
QueueHandle_t moisture_queue;

#define LED_PIN GPIO_NUM_15

// Read moisture sensor on ADC
void moisture_sensor_task(void *pvParameters) {
    adc_oneshot_unit_handle_t adc1_handle;
    adc_oneshot_unit_init_cfg_t init_config1 = {
    .unit_id = ADC_UNIT_1,
    // .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT, 
        .atten = ADC_ATTEN_DB_12,         
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_0, &config));

    int adc_val;
    
    while (1) {
        // read adc
        ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, ADC_CHANNEL_0, &adc_val));

        ESP_LOGI("SENSOR", "Reading taken: %d.", adc_val);
        
        // Push the value to the back of the queue. 
        xQueueSend(moisture_queue, &adc_val, 0);

        // sleep for 500ms (2Hz)
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

//Display values
void console_display_task(void *pvParameters) {
    int received_moisture;
    float moisture_val;

    float dry_threshold = 50;
    int dryness = 0;

    // initialize LEDs
    gpio_reset_pin(LED_PIN);
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);

    while (1) {
        // Pull data from the front of the queue.
        // 'portMAX_DELAY' tells the RTOS to pause this task infinitely until data arrives.
        if (xQueueReceive(moisture_queue, &received_moisture, portMAX_DELAY) == pdPASS) {
            
            // ESP_LOGI("LOGIC", "Received moisture data: %f", received_moisture);

            moisture_val = (received_moisture/4096.0) *100.0;

            ESP_LOGI("LOGIC", "Received moisture data: %.2f", moisture_val);
            
            // Alert logic
            if (moisture_val > dry_threshold){
                dryness = 1;
                
            } else{
                dryness = 0;
            }

            gpio_set_level(LED_PIN, dryness);
        }
    }
}


void app_main(void) {
    ESP_LOGI("MAIN", "Starting dual-task sensor system...");

    // start queue
    moisture_queue = xQueueCreate(5, sizeof(int));
    
    // Ensure the queue was created successfully in memory before starting tasks
    if (moisture_queue != NULL) {
        
        // 2. Create the Tasks
        xTaskCreate(moisture_sensor_task, "SensorTask", 2048, NULL, 5, NULL);
        xTaskCreate(console_display_task, "DisplayTask", 2048, NULL, 5, NULL);
        
    } else {
        ESP_LOGE("MAIN", "Failed to allocate memory for the queue!");
    }
}