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

#include "things_string.h"

#include <string.h>
#include "things_malloc.h"
#include "things_util.h"

#define TAG "[things_string]"

#ifdef ENABLE_THINGS_MALLOC
char *things_strdup(const char *str)
{
	if (str == NULL) {
		return NULL;
	}

	/* Allocate memory for original string length and 1 extra byte for '\0' */
	size_t length = strlen(str);
	char *dup = (char *)things_malloc(length + 1);
	if (dup != NULL) {
		memcpy(dup, str, length + 1);
	}

	return dup;
}
#endif

char *things_clone_string(const char *str)
{
	RET_NULL_IF_PARAM_IS_NULL(TAG, str);

	int len = strlen(str);
	char *dest_str = (char *)things_malloc(sizeof(char) *len + 1);
	if (NULL != dest_str) {
		strncpy(dest_str, str, len + 1);
	} else {
		THINGS_LOG_E(TAG, "Memory allocation failed.");
	}

	return dest_str;
}

void things_free_str_array(char **ptr, size_t size)
{
	RET_IF_PARAM_IS_NULL(TAG, ptr);
	RET_IF_PARAM_EXPR_IS_TRUE(TAG, size < 1);

	for (size_t index = 0; index < size; index++) {
		things_free(ptr[index]);
	}
	things_free(ptr);
}

int things_string_compare(const char *src, const char *dst)
{
	if ((NULL == src) || (NULL == dst)) {
		return -1;
	}

	int srcLen = strlen(src);
	int dstLen = strlen(dst);

	if (srcLen != dstLen) {
		return -1;
	}

	return strncmp(src, dst, dstLen);
}

int things_string_duplicate(const char *src, char **dst)
{
	RET_VAL_IF_PARAM_IS_NULL(TAG, dst, 0);

	if (NULL == src) {
		return 0;
	} else {
		int len = strlen(src);
		*dst = (char *)things_malloc(len + 1);
		if (NULL == *dst) {
			THINGS_LOG_E(TAG, "memory allocation failed.");
			return 0;
		}

		memset(*dst, 0, len + 1);
		things_strncpy(*dst, src, len);
	}
	return 1;
}

char *things_strcat(char *dest, size_t destSize, const char *src)
{
	size_t dest_len = 0;
	size_t src_len;

	if (dest == NULL || src == NULL || destSize == 0) {
		THINGS_LOG_E(TAG, "dest(%p) or src(%p) or dest_size=%u is NULL.",
					 (void *)dest, (void *)src, (unsigned int)destSize);
		return NULL;
	}

	while (dest_len < destSize && dest[dest_len] != '\0') {
		dest_len++;
	}

	if (dest_len == destSize) {
		THINGS_LOG_E(TAG, "Destination string is not terminated within dest_size=%u.", (unsigned int)destSize);
		return NULL;
	}

	src_len = strlen(src);
	if (src_len >= (destSize - dest_len)) {
		THINGS_LOG_E(TAG, "Source Size(%u) is over than Dest-FreeSize(%u).",
					 (unsigned int)src_len, (unsigned int)(destSize - dest_len - 1));
		return NULL;
	}

	memcpy(dest + dest_len, src, src_len + 1);
	return dest;
}

char *things_strncpy(char *destination, const char *source, size_t num)
{
	if (NULL == destination) {
		THINGS_LOG_E(TAG, "Destination String is NULL");
		return NULL;
	}

	if (NULL == source) {
		THINGS_LOG_E(TAG, "Input String is NULL");
		return NULL;
	}

	return strncpy(destination, source, num);
}
