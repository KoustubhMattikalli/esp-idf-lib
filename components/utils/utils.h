/**
 * @file utils.h
 * @author Koustubh Mattikalli
 * @defgroup utils useful helpers
 * @{
 *
 * ESP-IDF utils for application programs
 */

#ifndef __UTILS_H__
#define __UTILS_H__

#include "rom/ets_sys.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>


/**< Delay task in milliseconds (Blocks the current FreeRTOS task) */
#define delay_ms(x) vTaskDelay(pdMS_TO_TICKS(x))

/**< Delay in microseconds (Busy-wait/blocking) */
#define delay_us(x) ets_delay_us(x)

/**
 * @brief Validates a function argument.
 *
 * If the provided argument evaluates to NULL or 0, the calling function
 * immediately returns ESP_ERR_INVALID_ARG.
 *
 * @param VAL The argument, pointer, or expression to validate.
 */
#define CHECK_ARG(VAL) do {                  \
    if (!(VAL)) return ESP_ERR_INVALID_ARG;  \
} while (0)

/**
 * @brief Error propagation macro.
 *
 * Executes an expression (usually an ESP-IDF function) and captures its
 * return value. If the result is not ESP_OK, the macro returns that
 * specific error code to the caller immediately.
 *
 * @param x The expression or function call returning an esp_err_t.
 * @return Returns the error code if the check fails.
 */
#define CHECK(x) do {                        \
    esp_err_t __res = (x);                   \
    if (__res != ESP_OK) return __res;       \
} while (0)

/**@}*/

#endif//__UTILS_H__
