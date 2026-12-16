/*
 * THIS FILE IS MANUALLY MODIFIED AFTER FORK
 * COPIED FROM: example-usage/sen62_i2c_example_usage.c
 *
 * Generator:     sensirion-driver-generator 1.7.0
 * Product:       sen62
 * Model-Version: 1.2.1
 */
/*
 * Copyright (c) 2026, Sensirion AG
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * * Redistributions of source code must retain the above copyright notice, this
 *   list of conditions and the following disclaimer.
 *
 * * Redistributions in binary form must reproduce the above copyright notice,
 *   this list of conditions and the following disclaimer in the documentation
 *   and/or other materials provided with the distribution.
 *
 * * Neither the name of Sensirion AG nor the names of its
 *   contributors may be used to endorse or promote products derived from
 *   this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * Changes after fork:
 * Updated SEN62 Logger with CSV Timestamps & Clean 18-Hour Shutdown
 */

#include "sen62_i2c.h"
#include "sensirion_common.h"
#include "sensirion_i2c_hal.h"
#include <inttypes.h>  // PRIx64
#include <stdio.h>     // printf
#include <stdlib.h> // system
#include <time.h>   // time, localtime, strftime

#define sensirion_hal_sleep_us sensirion_i2c_hal_sleep_usec
#define RUN_DURATION_SECONDS 64800 // 18 hours = 64,800 seconds

int main(void) {
    int16_t error = NO_ERROR;
    sensirion_i2c_hal_init();
    sen62_init(SEN62_I2C_ADDR_6B);

    error = sen62_device_reset();
    if (error != NO_ERROR) {
        printf("error executing device_reset(): %i\n", error);
        return error;
    }
    sensirion_hal_sleep_us(1200000);
    int8_t serial_number[32] = {0};

    error = sen62_get_serial_number(serial_number, 32);
    if (error != NO_ERROR) {
        printf("error executing get_serial_number(): %i\n", error);
        return error;
    }
    printf("serial_number: %s\n", serial_number);
    error = sen62_start_continuous_measurement();
    if (error != NO_ERROR) {
        printf("error executing start_continuous_measurement(): %i\n", error);
        return error;
    }
    sensirion_hal_sleep_us(1100000);

    // Create a unique CSV filename using the startup date and time
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char filename[64];
    strftime(filename, sizeof(filename), "sen62_log_%Y%m%d_%H%M%S.csv", t);

    FILE *csv_file = fopen(filename, "w");
    if (csv_file == NULL) {
        printf("Error opening CSV file for writing!\n");
        return -1;
    }

    printf("Logging started to %s for %d seconds...\n", filename, RUN_DURATION_SECONDS);
    // Write CSV header for easy graphing in Excel, Python, or Google Sheets
    fprintf(csv_file, "timestamp,pm1p0,pm2p5,pm4p0,pm10p0,humidity,temperature\n");
    fflush(csv_file);

    float mass_concentration_pm1p0 = 0.0;
    float mass_concentration_pm2p5 = 0.0;
    float mass_concentration_pm4p0 = 0.0;
    float mass_concentration_pm10p0 = 0.0;
    float humidity = 0.0;
    float temperature = 0.0;
    // warn: use uint32_t (uint16_t maxes out at 65,535)
    // uint16_t repetition = 0;

    uint32_t repetition = 0;
    char time_buf[32];

    for (repetition = 0; repetition < RUN_DURATION_SECONDS; repetition++) {
        sensirion_hal_sleep_us(1000000);
        error = sen62_read_measured_values(
            &mass_concentration_pm1p0, &mass_concentration_pm2p5,
            &mass_concentration_pm4p0, &mass_concentration_pm10p0, &humidity,
            &temperature);
        if (error != NO_ERROR) {
            printf("error executing read_measured_values(): %i\n", error);
            continue;
        }
        
        // Capture current ISO timestamp
        now = time(NULL);
        t = localtime(&now);
        strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", t);

        // Print to console for real-time monitoring
        printf("[%s] ", time_buf);
        printf("pm1p0: %.2f ", mass_concentration_pm1p0);
        printf("pm2p5: %.2f ", mass_concentration_pm2p5);
        printf("pm4p0: %.2f ", mass_concentration_pm4p0);
        printf("pm10p0: %.2f ", mass_concentration_pm10p0);
        printf("humidity: %.2f ", humidity);
        printf("temperature: %.2f\n", temperature);

        // Write to CSV file
        fprintf(csv_file, "%s,", time_buf);
        fprintf(csv_file, "%.2f,", mass_concentration_pm1p0);
        fprintf(csv_file, "%.2f,", mass_concentration_pm2p5);
        fprintf(csv_file, "%.2f,", mass_concentration_pm4p0);
        fprintf(csv_file, "%.2f,", mass_concentration_pm10p0);
        fprintf(csv_file, "%.2f,", humidity);
        fprintf(csv_file, "%.2f\n", temperature);
        // warn: flush in chunks to reduce SD card wear
        // glibc flushes in 4kb chunks by default, good enough for now
        // fflush(csv_file);
    }
    
    printf("18-hour limit reached. Stopping sensor and shutting down Pi...\n");
    // Close the CSV file
    fclose(csv_file);

    // Cleanly stop the sensor
    error = sen62_stop_measurement();
    if (error != NO_ERROR) {
        printf("error executing stop_measurement(): %i\n", error);
        return error;
    }

    // Flush filesystem buffers and trigger clean OS shutdown
    system("sync");
    system("sudo shutdown -h now");
    return NO_ERROR;
}
