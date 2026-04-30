#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

#define I2C_SDA_PIN         1
#define I2C_SCL_PIN         2
#define I2C_PORT            I2C_NUM_0

#define SSD1306_ADDR        0x3C
#define DS1307_ADDR         0x68

static const char *TAG = "I2C_CLOCK";

static const uint8_t font5x8[43][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x60, 0x60, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x3E, 0x51, 0x49, 0x45, 0x3E},
    {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4B, 0x31},
    {0x18, 0x14, 0x12, 0x7F, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x30},
    {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1E},
    {0x00, 0x36, 0x36, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00},
    {0x7E, 0x11, 0x11, 0x11, 0x7E},
    {0x7F, 0x49, 0x49, 0x49, 0x36},
    {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x22, 0x1C},
    {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 0x09, 0x09, 0x09, 0x01},
    {0x3E, 0x41, 0x49, 0x49, 0x7A},
    {0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01},
    {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x0C, 0x02, 0x7F},
    {0x7F, 0x04, 0x08, 0x10, 0x7F},
    {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06},
    {0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x7F, 0x09, 0x19, 0x29, 0x46},
    {0x46, 0x49, 0x49, 0x49, 0x31},
    {0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F},
    {0x3F, 0x40, 0x38, 0x40, 0x3F},
};

typedef struct {
    uint8_t sec, min, hour;
    uint8_t day, date, month, year;
} rtc_time_t;

const char* days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

uint8_t bcd_to_dec(uint8_t val) { return (val >> 4) * 10 + (val & 0x0F); }
uint8_t dec_to_bcd(uint8_t val) { return ((val / 10) << 4) | (val % 10); }

i2c_master_bus_handle_t bus_handle;
i2c_master_dev_handle_t oled_handle;
i2c_master_dev_handle_t rtc_handle;

void i2c_init() {
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_PORT,
        .scl_io_num = I2C_SCL_PIN,
        .sda_io_num = I2C_SDA_PIN,
        .glitch_ignore_cnt = 7,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus_handle));

    i2c_device_config_t oled_cfg = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = SSD1306_ADDR, .scl_speed_hz = 400000};
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &oled_cfg, &oled_handle));

    i2c_device_config_t rtc_cfg = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = DS1307_ADDR, .scl_speed_hz = 100000};
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &rtc_cfg, &rtc_handle));
}

void rtc_read_time(rtc_time_t *time) {
    uint8_t reg = 0x00;
    uint8_t data[7];

    i2c_master_transmit_receive(rtc_handle, &reg, 1, data, 7, -1);

    time->sec   = bcd_to_dec(data[0] & 0x7F);
    time->min   = bcd_to_dec(data[1]);
    time->hour  = bcd_to_dec(data[2] & 0x3F);
    time->day   = bcd_to_dec(data[3]);
    time->date  = bcd_to_dec(data[4]);
    time->month = bcd_to_dec(data[5]);
    time->year  = bcd_to_dec(data[6]);
}

void oled_send_cmd(uint8_t cmd) {
    uint8_t buffer[2] = {0x00, cmd};
    i2c_master_transmit(oled_handle, buffer, 2, -1);
}

void oled_init() {
    uint8_t init_cmds[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
        0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12,
        0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF
    };
    for (int i = 0; i < sizeof(init_cmds); i++) {
        oled_send_cmd(init_cmds[i]);
    }
}

void oled_clear() {
    oled_send_cmd(0x21);
    oled_send_cmd(0x00);
    oled_send_cmd(0x7F);

    oled_send_cmd(0x22);
    oled_send_cmd(0x00);
    oled_send_cmd(0x07);

    uint8_t zero_payload[17];
    zero_payload[0] = 0x40;

    for (int i = 1; i < 17; i++) {
        zero_payload[i] = 0x00;
    }

    for (int i = 0; i < 64; i++) {
        i2c_master_transmit(oled_handle, zero_payload, 17, -1);
    }
}

void oled_set_cursor(uint8_t col, uint8_t page) {
    oled_send_cmd(0xB0 + page);
    oled_send_cmd(0x00 | (col & 0x0F));
    oled_send_cmd(0x10 | ((col >> 4) & 0x0F));
}

void oled_print_char(char c) {
    uint8_t index = 0;

    if (c == ' ') index = 0;
    else if (c == '.') index = 1;
    else if (c >= '0' && c <= ':') index = c - '0' + 3;
    else if (c >= 'A' && c <= 'W') index = c - 'A' + 20;
    else return;

    uint8_t buffer[6];
    buffer[0] = 0x40;
    for (int i = 0; i < 5; i++) {
        buffer[i + 1] = font5x8[index][i];
    }
    i2c_master_transmit(oled_handle, buffer, 6, -1);

    uint8_t space[2] = {0x40, 0x00};
    i2c_master_transmit(oled_handle, space, 2, -1);
}

void oled_print_str(const char* str) {
    while (*str) {
        oled_print_char(*str++);
    }
}

void display_update(rtc_time_t *t) {
    char time_str[16];
    char date_str[24];

    sprintf(time_str, "%02d:%02d:%02d", t->hour, t->min, t->sec);
    sprintf(date_str, "%s %02d.%02d.20%02d", days[t->day - 1], t->date, t->month, t->year);

    oled_set_cursor(30, 2);
    oled_print_str(time_str);

    oled_set_cursor(10, 4);
    oled_print_str(date_str);
}

void rtc_set_time(rtc_time_t *time) {
    uint8_t data[8];
    data[0] = 0x00;
    data[1] = dec_to_bcd(time->sec);
    data[2] = dec_to_bcd(time->min);
    data[3] = dec_to_bcd(time->hour);
    data[4] = dec_to_bcd(time->day);
    data[5] = dec_to_bcd(time->date);
    data[6] = dec_to_bcd(time->month);
    data[7] = dec_to_bcd(time->year);
    i2c_master_transmit(rtc_handle, data, 8, -1);
}

static void rtc_set_from_compile_time(void) {
    const char* months_str = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char mon_str[4];
    int day, year, hour, min, sec;

    sscanf(__DATE__, "%3s %d %d", mon_str, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &min, &sec);

    int month = 1;
    for (int i = 0; i < 12; i++) {
        if (strncmp(mon_str, months_str + i * 3, 3) == 0) {
            month = i + 1;
            break;
        }
    }

    rtc_time_t t = {
        .sec   = sec,
        .min   = min,
        .hour  = hour,
        .day   = 1,
        .date  = day,
        .month = month,
        .year  = year - 2000
    };

    rtc_set_time(&t);
    ESP_LOGI(TAG, "Час встановлено: %02d:%02d:%02d %02d.%02d.%04d",
             hour, min, sec, day, month, year);
}

static bool rtc_needs_init(void) {
    rtc_time_t t;
    rtc_read_time(&t);
    return (t.year == 0 && t.month == 0);
}

void app_main(void) {

    i2c_init();
    oled_init();
    oled_clear();

    if (rtc_needs_init()) {
        ESP_LOGI(TAG, "RTC не ініціалізований — встановлюємо час...");
        rtc_set_from_compile_time();
    } else {
        ESP_LOGI(TAG, "RTC вже налаштований, пропускаємо.");
    }

    rtc_time_t current_time;

    while (1) {
        rtc_read_time(&current_time);
        display_update(&current_time);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
