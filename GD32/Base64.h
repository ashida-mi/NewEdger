#pragma once
# ifndef __BASE64_H__
# define __BASE64_H__

int encodeBase64(unsigned char* bin_buff, char* asc_buff, int size);
int decodeBase64(unsigned char* bin_buff, char* asc_buff, int size);

# endif // !__BASE64_H__
