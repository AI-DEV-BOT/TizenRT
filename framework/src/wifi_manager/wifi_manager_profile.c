/****************************************************************************
 *
 * Copyright 2018 Samsung Electronics All Rights Reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND,
 * either express or implied. See the License for the specific
 * language governing permissions and limitations under the License.
 *
 ****************************************************************************/

#include <tinyara/config.h>

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <limits.h>
#include <dirent.h>
#include <sys/types.h>
#include <errno.h>
#include <fcntl.h>
#include <wifi_manager/wifi_manager.h>
#include <security/security_api.h>
#include <tinyara/net/if/wifi.h>
#include <tinyara/net/netlog.h>
#ifdef CONFIG_WIFI_PROFILE_SECURESTORAGE
#include <tinyara/ss_slot_index.h>
#endif
#include "wifi_manager_profile.h"

#define WIFI_PROFILE_USE_ETC
#define TAG "[WM]"

#define WIFI_PROFILE_PATH "/mnt/"
#define WIFI_PROFILE_FILENAME "wifi.conf"
#define WIFI_PROFILE_FILENAME_INTERNAL "wifi_connected.conf"

#define DELIMITER "\t"
#define DELI_LEN 1

#define WIFI_PROFILE_BUFSIZE 128

/*
 * Internal Functions
 */

static int _wifi_profile_append_string(char *buf, uint32_t buf_size, const char *data, int *pos)
{
	if (*pos < 0 || (uint32_t)*pos >= buf_size) {
		return -1;
	}

	int written = snprintf(buf + *pos, buf_size - (uint32_t)*pos, "%s" DELIMITER, data);
	if (written < 0 || (uint32_t)written >= buf_size - (uint32_t)*pos) {
		return -1;
	}

	*pos += written;
	return 0;
}

static int _wifi_profile_append_integer(char *buf, uint32_t buf_size, int data, int *pos)
{
	if (*pos < 0 || (uint32_t)*pos >= buf_size) {
		return -1;
	}

	int written = snprintf(buf + *pos, buf_size - (uint32_t)*pos, "%d" DELIMITER, data);
	if (written < 0 || (uint32_t)written >= buf_size - (uint32_t)*pos) {
		return -1;
	}

	*pos += written;
	return 0;
}

static int _wifi_profile_decode_integer(char *buf, uint32_t buf_size, int *pos, int *data)
{
	if (*pos < 0 || (uint32_t)*pos >= buf_size) {
		return -1;
	}

	errno = 0;
	char *endptr = NULL;
	long value = strtol(buf + *pos, &endptr, 10);
	if (endptr == buf + *pos || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
		return -1;
	}

	if (endptr < buf || (uint32_t)(endptr - buf) >= buf_size || *endptr != DELIMITER[0]) {
		return -1;
	}

	*data = (int)value;
	*pos = (int)(endptr - buf) + DELI_LEN;
	return 0;
}

static int _wifi_profile_decode_string(char *buf, uint32_t buf_size, char *data, uint32_t data_size, int *pos, int len)
{
	if (*pos < 0 || len < 0 || (uint32_t)len >= data_size) {
		return -1;
	}

	if ((uint32_t)*pos >= buf_size || (uint32_t)len >= buf_size - (uint32_t)*pos) {
		return -1;
	}

	if (buf[*pos + len] != DELIMITER[0]) {
		return -1;
	}

	memcpy(data, buf + *pos, len);
	data[len] = '\0';
	*pos += len + DELI_LEN;
	return 0;
}

static int _wifi_profile_serialize(char *buf, uint32_t buf_size, wifi_manager_ap_config_s *config)
{
	memset(buf, 0, buf_size);
	int pos = 0;
	if (_wifi_profile_append_integer(buf, buf_size, config->ssid_length, &pos) < 0 ||
		_wifi_profile_append_string(buf, buf_size, config->ssid, &pos) < 0) {
		return -1;
	}

	int auth_type = (int)config->ap_auth_type;
	if (_wifi_profile_append_integer(buf, buf_size, auth_type, &pos) < 0) {
		return -1;
	}

	if (config->ap_auth_type == WIFI_MANAGER_AUTH_OPEN) {
		return pos + 1;
	}

	if (_wifi_profile_append_integer(buf, buf_size, config->passphrase_length, &pos) < 0 ||
		_wifi_profile_append_string(buf, buf_size, config->passphrase, &pos) < 0) {
		return -1;
	}

	int crypto_type = (int)config->ap_crypto_type;
	if (_wifi_profile_append_integer(buf, buf_size, crypto_type, &pos) < 0) {
		return -1;
	}

	return pos + 1;
}

static int _wifi_profile_deserialize(wifi_manager_ap_config_s *config, char *buf, uint32_t buf_size)
{
	int pos = 0;
	int ssid_length = 0;
	if (_wifi_profile_decode_integer(buf, buf_size, &pos, &ssid_length) < 0 ||
		ssid_length < 0 || ssid_length > WIFIMGR_SSID_LEN) {
		return -1;
	}
	config->ssid_length = (unsigned int)ssid_length;
	if (_wifi_profile_decode_string(buf, buf_size, config->ssid, sizeof(config->ssid), &pos, ssid_length) < 0) {
		return -1;
	}

	int auth_type = 0;
	if (_wifi_profile_decode_integer(buf, buf_size, &pos, &auth_type) < 0 ||
		auth_type < WIFI_MANAGER_AUTH_OPEN || auth_type > WIFI_MANAGER_AUTH_UNKNOWN) {
		return -1;
	}
	config->ap_auth_type = (wifi_manager_ap_auth_type_e)auth_type;
	if (config->ap_auth_type == WIFI_MANAGER_AUTH_OPEN) {
		config->passphrase_length = 0;
		config->passphrase[0] = '\0';
		config->ap_crypto_type = WIFI_MANAGER_CRYPTO_NONE;
		return 0;
	}

	int passphrase_length = 0;
	if (_wifi_profile_decode_integer(buf, buf_size, &pos, &passphrase_length) < 0 ||
		passphrase_length < 0 || passphrase_length > WIFIMGR_PASSPHRASE_LEN) {
		return -1;
	}
	config->passphrase_length = (unsigned int)passphrase_length;
	if (_wifi_profile_decode_string(buf, buf_size, config->passphrase,
									sizeof(config->passphrase), &pos, passphrase_length) < 0) {
		return -1;
	}

	int crypto_type = 0;
	if (_wifi_profile_decode_integer(buf, buf_size, &pos, &crypto_type) < 0 ||
		crypto_type < WIFI_MANAGER_CRYPTO_NONE || crypto_type > WIFI_MANAGER_CRYPTO_UNKNOWN) {
		return -1;
	}
	config->ap_crypto_type = (wifi_manager_ap_crypto_type_e)crypto_type;

	return 0;
}

#ifndef CONFIG_WIFI_PROFILE_SECURESTORAGE
static int _wifi_profile_store_file(char *buf, unsigned int buf_size, int internal)
{
	FILE *fp;
	if (internal > 0) {
		fp = fopen(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME_INTERNAL, "w+");
	} else {
		fp = fopen(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME, "w+");
	}

	if (!fp) {
		NET_LOGE(TAG, "file open error(%d)\n", errno);
		return -1;
	}

	int ret = fwrite(buf, 1, buf_size, fp);
	if (ret < 0) {
		NET_LOGE(TAG, "file write error(%d)\n", errno);
		fclose(fp);
		return -1;
	}
	fclose(fp);
	return 0;
}


static int _wifi_profile_read_file(char *buf, unsigned int buf_size, int internal)
{
	FILE *fp;
	if (internal > 0) {
		fp = fopen(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME_INTERNAL, "r");
	} else {
		fp = fopen(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME, "r");
	}
	if (!fp) {
		NET_LOGE(TAG, "file open error(%d)\n", errno);
		return -1;
	}

	int ret = fread(buf, 1, buf_size, fp);
	if (ret <= 0) {
		NET_LOGE(TAG, "fread fail\n");
		fclose(fp);
		return -1;
	} else if (ret >= (int)buf_size) {
		NET_LOGE(TAG, "file is corrupted\n");
		fclose(fp);
		return -1;
	}
	buf[ret] = '\0';
	fclose(fp);
	return ret + 1;
}
#endif

/*
 * Public Functions
 */

trwifi_result_e wifi_profile_init(void)
{
#ifndef CONFIG_WIFI_PROFILE_SECURESTORAGE
#ifdef WIFI_PROFILE_USE_ETC
	int ret = 0;
	DIR *dir = opendir(WIFI_PROFILE_PATH);
	if (!dir) {
		NET_LOGE(TAG, "error reason (%d)\n", errno);
		if (errno == ENOENT || errno == ENOTDIR) {
			ret = mkdir(WIFI_PROFILE_PATH, 0777);
			if (ret < 0) {
				return TRWIFI_FILE_ERROR;
			}
		} else {
			return TRWIFI_FILE_ERROR;
		}
	}
	closedir(dir);
#endif
#endif
	return TRWIFI_SUCCESS;
}

trwifi_result_e wifi_profile_reset(int internal)
{
	int ret = -1;
#ifdef CONFIG_WIFI_PROFILE_SECURESTORAGE
	char buf = '\0';
	security_handle hnd;
	security_error err = security_init(&hnd);
	if (err != SECURITY_OK) {
		NET_LOGE(TAG, "Reset wi-fi profile in SS fail\n", ret);
		return TRWIFI_FILE_ERROR;
	}
	security_data data = {&buf, 1};
	char ss_name[7] = {0,};
	int index = WIFI_PROFILE_SS_INDEX;
	if (internal > 0) {
		index = WIFI_PROFILE_SS_INDEX_INTERNAL;
	}
	snprintf(ss_name, 7, "ss/%d", index);
	err = ss_write_secure_storage(hnd, ss_name, 0, &data);
	if (err != SECURITY_OK) {
		security_deinit(hnd);
		return TRWIFI_FILE_ERROR;
	}

	security_deinit(hnd);

#else
	if (internal > 0) {
		ret = unlink(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME_INTERNAL);
	} else {
		ret = unlink(WIFI_PROFILE_PATH WIFI_PROFILE_FILENAME);
	}
	if (ret < 0) {
		NET_LOGE(TAG, "Delete Wi-Fi profile fail(%d)\n", errno);
		return TRWIFI_FILE_ERROR;
	}
#endif
	return TRWIFI_SUCCESS;
}

trwifi_result_e wifi_profile_write(wifi_manager_ap_config_s *config, int internal)
{
	char buf[WIFI_PROFILE_BUFSIZE];
	int ret = 0;
	int len = 0;
	len = _wifi_profile_serialize(buf, WIFI_PROFILE_BUFSIZE, config);
	if (len < 0) {
		return TRWIFI_FAIL;
	}
	NET_LOGV(TAG, "store data to file: buffer len(%d)\n", len);
#ifdef CONFIG_WIFI_PROFILE_SECURESTORAGE
	security_handle hnd;
	security_error err = security_init(&hnd);
	if (err != SECURITY_OK) {
		NET_LOGE(TAG, "Write Wi-Fi info in SS fail\n", ret);
		return TRWIFI_FILE_ERROR;
	}
	char ss_name[7] = {0,};
	int index = WIFI_PROFILE_SS_INDEX;
	if (internal > 0) {
		index = WIFI_PROFILE_SS_INDEX_INTERNAL;
	}
	snprintf(ss_name, 7, "ss/%d", index);

	security_data data = {&buf, len};

	err = ss_write_secure_storage(hnd, ss_name, 0, &data);
	if (err != SECURITY_OK) {
		security_deinit(hnd);
		return TRWIFI_FILE_ERROR;
	}

	security_deinit(hnd);

#else
	ret = _wifi_profile_store_file(buf, len, internal);
	if (ret < 0) {
		return TRWIFI_FILE_ERROR;
	}
#endif

	return TRWIFI_SUCCESS;
}


trwifi_result_e wifi_profile_read(wifi_manager_ap_config_s *config, int internal)
{
	char buf[WIFI_PROFILE_BUFSIZE] = {0,};
	int ret = -1;
#ifdef CONFIG_WIFI_PROFILE_SECURESTORAGE
	/////////////////////////////////////////////////////////////////////////////////////////
	//
	// max size:
	// ssid(31) + tab(1) + ssid_length(2) + tab(1) + ap_type(1) + tab(1) +
	// passphrase(63) + tab(1) + passphrase length(2) + tab(1) + crypto type(1) == 105
	// file size of wifi.conf should not exceed 107(+EOF)
	// ssid_length and passphrase length are stored as character.
	//
	/////////////////////////////////////////////////////////////////////////////////////////

	security_handle hnd;
	security_error err = security_init(&hnd);
	if (err != SECURITY_OK) {
		NET_LOGE(TAG, "Read Wi-Fi info in SS fail\n", ret);
		return TRWIFI_FILE_ERROR;
	}

	char ss_name[7] = {0,};
	int index = WIFI_PROFILE_SS_INDEX;
	if (internal > 0) {
		index = WIFI_PROFILE_SS_INDEX_INTERNAL;
	}
	snprintf(ss_name, 7, "ss/%d", index);

	security_data data = {buf, WIFI_PROFILE_BUFSIZE};

	err = ss_read_secure_storage(hnd, ss_name, 0, &data);
	if (err != SECURITY_OK) {
		security_deinit(hnd);
		return TRWIFI_FILE_ERROR;
	}

	if (data.length == 0 || data.length >= WIFI_PROFILE_BUFSIZE) {
		NET_LOGE(TAG, "Wi-Fi profile data length is invalid");
		security_deinit(hnd);
		return TRWIFI_FILE_ERROR;
	}
	buf[data.length] = '\0';
	ret = data.length + 1;
	security_deinit(hnd);

	NET_LOGV(TAG, "read data len(%u)\n", data.length);

#else
	ret = _wifi_profile_read_file(buf, WIFI_PROFILE_BUFSIZE, internal);
	if (ret < 0) {
		return TRWIFI_FILE_ERROR;
	}
#endif
	ret = _wifi_profile_deserialize(config, buf, ret);
	if (ret < 0) {
		return TRWIFI_FILE_ERROR;
	}

	return TRWIFI_SUCCESS;
}
