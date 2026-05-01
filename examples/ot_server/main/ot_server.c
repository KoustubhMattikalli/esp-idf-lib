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

#define TAG "ot_server"

static otUdpSocket socket;
static bool sock_init = false;

void ot_udp_receive_callback(void *aContext, otMessage *aMessage, const otMessageInfo *aMessageInfo)
{
    char buf[1024];
    uint16_t length = otMessageGetLength(aMessage) - otMessageGetOffset(aMessage);

    if(length >= sizeof(buf))
	length = sizeof(buf) - 1;

    otMessageRead(aMessage, otMessageGetOffset(aMessage), buf, length);
    buf[length] = '\0';

    char addr_string[OT_IP6_ADDRESS_STRING_SIZE];
    otIp6AddressToString(&aMessageInfo->mPeerAddr, addr_string, sizeof(addr_string));

    ESP_LOGI(TAG, "Message from[%s : %d]", addr_string, aMessageInfo->mPeerPort);
    ESP_LOGI(TAG, "Data: %s", buf);
}

esp_err_t ot_udp_init(otInstance *instance)
{
    otSockAddr sock_addr;

    memset(&sock_addr, 0, sizeof(sock_addr));
    sock_addr.mPort = 1234;

//    if (!otUdpIsOpen(instance, &socket)) {
	if (OT_ERROR_NONE != otUdpOpen(instance, &socket, ot_udp_receive_callback, NULL)) {
	    ESP_LOGE(TAG, "Failed to open UDP socket");
	    return ESP_FAIL;
	}
  //  }

    if (OT_ERROR_NONE != otUdpBind(instance, &socket, &sock_addr, OT_NETIF_BACKBONE)) {
	ESP_LOGE(TAG, "Failed to bind UDP socket");
	return ESP_FAIL;
    }

    return ESP_OK;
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
