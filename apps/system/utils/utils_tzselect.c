/****************************************************************************
 *
 * Copyright 2020 Samsung Electronics All Rights Reserved.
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
#include <tinyara/ascii.h>

#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>


#include <tinyara/fs/fs.h>
#include <tinyara/fs/dirent.h>

#ifdef CONFIG_LIBC_TZDIR
#define TZDIR CONFIG_LIBC_TZDIR
#else
#define TZDIR "/usr/local/etc/zoneinfo"
#endif

#define MAX_FOLDER_SIZE      50
#define MAX_FILE_SIZE        50
#define MAX_TZ_NAME_LEN      (NAME_MAX + 1)
#define MAX_PATH_LEN         PATH_MAX

#define TZ_SELECT_MULTIPLE_TIMES 1

static char file_name[MAX_FILE_SIZE][MAX_TZ_NAME_LEN];
static char folder_name[MAX_FOLDER_SIZE][MAX_TZ_NAME_LEN];

static bool copy_tz_entry(char entry_list[][MAX_TZ_NAME_LEN], int *entry_size, int max_size,
						  const char *name, const char *entry_type)
{
	if (*entry_size >= max_size) {
		printf("Too many timezone %s entries.\n", entry_type);
		return false;
	}

	if (strlcpy(entry_list[*entry_size], name, MAX_TZ_NAME_LEN) >= MAX_TZ_NAME_LEN) {
		printf("Timezone %s name is too long: %s\n", entry_type, name);
		return false;
	}

	(*entry_size)++;
	return true;
}

static bool append_tz_path(char *dirpath, const char *name)
{
	size_t len = strlen(dirpath);
	int written;

	if (len >= MAX_PATH_LEN) {
		printf("Timezone path is too long: %s\n", dirpath);
		return false;
	}

	written = snprintf(dirpath + len, MAX_PATH_LEN - len, "/%s", name);
	if (written < 0 || (size_t)written >= MAX_PATH_LEN - len) {
		printf("Timezone path is too long: %s/%s\n", dirpath, name);
		return false;
	}

	return true;
}

bool search_tz(char *dirpath)
{
	DIR *dirp;
	char c;
	struct dirent *entryp;
	int num = 0;
	int file_size = 0;
	int folder_size = 0;
	bool ret = true;

	dirp = opendir(dirpath);
	if (!dirp) {
		printf("Failed to open directory %s\n", dirpath);
		return false;
	}
	while ((entryp = readdir(dirp)) != NULL) {
		if (strcmp(entryp->d_name, ".") == 0 ||
			strcmp(entryp->d_name, "..") == 0) {
			continue;
		}

		if (!DIRENT_ISDIRECTORY(entryp->d_type)) {
			if (!copy_tz_entry(file_name, &file_size, MAX_FILE_SIZE, entryp->d_name, "file")) {
				ret = false;
				goto done;
			}
		} else {
			if (!copy_tz_entry(folder_name, &folder_size, MAX_FOLDER_SIZE, entryp->d_name, "folder")) {
				ret = false;
				goto done;
			}
		}
	}

	printf("Folder : \n");
	for (int i = 1; i <= folder_size; i++) {
		printf("%d) %8s \t", i , folder_name[i - 1]);
		if ((i & 3) == 0) {
			printf("\n");
		}
	}

	printf("\nFile : \n");
	for (int i = 1; i <= file_size; i++) {
		printf("%d) %8s \t", folder_size + i, file_name[i - 1]);
		if ((i & 3) == 0) {
			printf("\n");
		}
	}

	printf("\nSelect : \n");
	while (1) {
		c = getchar();
		if ('0' <= c && c <= '9') {
			num *= 10;
			num += c - '0';
			putchar(c);
		}
		if (c == ASCII_CR) {
			break;
		}
	}
	printf("\n");

	if (1 <= num && num <= folder_size) {
		if (!append_tz_path(dirpath, folder_name[num - 1])) {
			ret = false;
			goto done;
		}
		ret = search_tz(dirpath);
	} else if (folder_size < num && num <= folder_size + file_size) {
		ret = append_tz_path(dirpath, file_name[num - folder_size - 1]);
	} else {
		printf("Out of index range.");
		ret = false;
	}

done:
	closedir(dirp);
	return ret;
}

int utils_tzselect(int argc, char **args)
{	
	char path[MAX_PATH_LEN];
	bool ret;
	if (strlcpy(path, TZDIR, sizeof(path)) >= sizeof(path)) {
		printf("Timezone root path is too long: %s\n", TZDIR);
		return 0;
	}
	ret = search_tz(path);
	if (ret) {
		setenv("TZ", path, TZ_SELECT_MULTIPLE_TIMES);
		printf("Set time zone : %s\n", path);
		tzset();
	} else {
		printf("The time zone is not set.\n");
	}
	return 0;
}
