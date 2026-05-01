#include <stdio.h>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_vfs_eventfd.h"
#include "nvs_flash.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "esp_openthread_netif_glue.h"
#include "esp_openthread_types.h"
#include "esp_ot_config.h"
#include "openthread/udp.h"
#include "utils.h"

#define TAG "ot_client"

static otUdpSocket socket;
static bool sock_init = false;

esp_err_t ot_udp_init(otInstance *instance)
{
    if (!otUdpIsOpen(instance, &socket)) {
	if (OT_ERROR_NONE != otUdpOpen(instance, &socket, NULL, NULL)) {
	    ESP_LOGE(TAG, "Failed to open UDP socket");
	    return ESP_FAIL;
	}
    }
    return ESP_OK;
}

esp_err_t udp_send_data(char *message)
{
    otInstance *instance = esp_openthread_get_instance();

    otMessageInfo messageInfo;
    memset(&messageInfo, 0, sizeof(messageInfo));

    // Set destination to mesh-local all nodes multicast address
    otIp6AddressFromString("ff03::1", &messageInfo.mPeerAddr);
    messageInfo.mPeerPort = 1234;

    otMessage *msg = otUdpNewMessage(instance, NULL);
    if (msg == NULL) {
	ESP_LOGE(TAG, "Failed to create UDP message");
	return ESP_FAIL;
    }

    if (OT_ERROR_NONE != otMessageAppend(msg, message, strlen(message))) {
	ESP_LOGE(TAG, "Failed to append data to message");
	return ESP_FAIL;
    }

    if (OT_ERROR_NONE != otUdpSend(instance,&socket, msg, &messageInfo)) {
	ESP_LOGE(TAG, "Failed to send UDP message");
	otMessageFree(msg);
	return ESP_FAIL;
    }

    ESP_LOGI(TAG, "sent message successfully");
    return ESP_OK;
}

static void sender_task(void *pvParameters)
{
    int count = 0;
    char buff[64];
    while (true) {
	memset(buff, 0, sizeof(buff));
	sprintf(buff, "count - %d", ++count);
	udp_send_data(buff);
	delay_ms(5);
    }
}

static void ot_indicator_change_callback(otChangedFlags changed_flags, void* ctx)
{
    otInstance *instance = esp_openthread_get_instance();
    otDeviceRole role = otThreadGetDeviceRole(instance);

    if (role == OT_DEVICE_ROLE_DISABLED) {
	ESP_LOGI(TAG, "Role: Disabled");
    } else if (role == OT_DEVICE_ROLE_DETACHED) {
	ESP_LOGI(TAG, "Role: Detached");
    } else if (role == OT_DEVICE_ROLE_LEADER) {
	ESP_LOGI(TAG, "Role: Leader");
    } else if (role == OT_DEVICE_ROLE_ROUTER) {
	ESP_LOGI(TAG, "Role: Router");
    } else if (role == OT_DEVICE_ROLE_CHILD) {
	ESP_LOGI(TAG, "Role: Child");
    }
    if (role >= OT_DEVICE_ROLE_CHILD && sock_init == false) {
	esp_openthread_lock_acquire(portMAX_DELAY);
	if ( ESP_OK == ot_udp_init(instance)){
	    sock_init = true;
	    xTaskCreate(sender_task, "sender_task", 4096, NULL, 5, NULL);
	}
	esp_openthread_lock_release();
    }
}

esp_err_t esp_openthread_state_indicator_init(otInstance *instance)
{
    ESP_RETURN_ON_FALSE(otSetStateChangedCallback(instance, ot_indicator_change_callback, NULL) == OT_ERROR_NONE,
	    ESP_FAIL, TAG, "Failed to install state change callback");
    return ESP_OK;
}

void ot_network_auto_start(void)
{
    otOperationalDatasetTlvs dataset;
    esp_openthread_lock_acquire(portMAX_DELAY);
    otError error = otDatasetGetActiveTlvs(esp_openthread_get_instance(), &dataset);
    ESP_ERROR_CHECK(esp_openthread_auto_start((error == OT_ERROR_NONE) ? &dataset : NULL));
    esp_openthread_lock_release();
}

void app_main(void)
{
    esp_vfs_eventfd_config_t eventfd_config = {
	.max_fds = 3,
    };
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_vfs_eventfd_register(&eventfd_config));

    esp_openthread_config_t config = {
	.netif_config = ESP_NETIF_DEFAULT_OPENTHREAD(),
	.platform_config = {
	    .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
	    .host_config = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
	    .port_config = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
	},
    };
    ESP_ERROR_CHECK(esp_openthread_start(&config));
    ESP_ERROR_CHECK(esp_openthread_state_indicator_init(esp_openthread_get_instance()));
    ot_network_auto_start();
}
