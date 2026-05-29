/****************************************************************************
 *
 * Copyright 2017 Samsung Electronics All Rights Reserved.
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
/****************************************************************************
 * Included Files
 ****************************************************************************/
#include <arpa/inet.h>
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <protocols/smtp.h>

/****************************************************************************
 * Private Functions
 ****************************************************************************/
static void show_usage(const char *program)
{
	printf("Usage:\n");
	printf("   %s [xx.xx.xx.xx] [yy.yy.yy.yy] [To:] [From:] [Subject] [Message]\n", program);
	printf("  xx.xx.xx.xx is the IP address of the SMTP server\n");
	printf("  yy.yy.yy.yy is the IP address of the SMTP client(localhost)\n");
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/
int smtpc_main(int argc, char *argv[])
{
	int msglen;
	int result_smtp;
	void *handle = NULL;
	struct in_addr addr;

	if (argc != 7) {
		show_usage(argv[0]);
		return -1;
	}

	printf("SMTP Client Start!!\n\n------------------------\n\n");
	msglen = strlen(argv[6]);

	handle = (void *)smtp_open();
	if (handle != NULL) {
		printf("1. smtp_open : Successed\n");
	} else {
		printf("1. smtp_open : failed\n");
		return -1;
	}

	if (inet_pton(AF_INET, argv[1], &(addr.s_addr)) != 1) {
		printf("2. smtp_configure : invalid SMTP server address\n");
		smtp_close(handle);
		return -1;
	}

	smtp_configure(handle, argv[2], &addr.s_addr);
	printf("2. smtp_configure : Successed\n");

	result_smtp = smtp_send(handle, argv[3], NULL, argv[4], argv[5], argv[6], msglen);
	if (result_smtp == OK) {
		printf("3. smtp_send : Successed\n");
	} else {
		printf("3. smtp_send : failed\n");
		smtp_close(handle);
		return -1;
	}

	smtp_close(handle);
	printf("------------------------\n\nstmp client test finish!!\n");
	return 0;
}
