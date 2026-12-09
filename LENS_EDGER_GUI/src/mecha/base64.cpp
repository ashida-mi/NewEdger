// base64.c
//
//	Base64
//
//	2024/01/07	h.sumi
//	2024/01/08	h.sumi
//	2024/01/09	h.sumi
//	2025/08/01	h.sumi
//

#include "base64.h"

	static const char base64_binary[64] =
	{
		'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O','P',
		'Q','R','S','T','U','V','W','X','Y','Z','a','b','c','d','e','f',
		'g','h','i','j','k','l','m','n','o','p','q','r','s','t','u','v',
		'w','x','y','z','0','1','2','3','4','5','6','7','8','9','+','/',
	};

	static const char binary_base64[256] =
	{
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 62,  0,  0,  0, 63,
		52, 53, 54, 55, 56, 57, 58, 59, 60, 61,  0,  0,  0,  0,  0,  0,
		 0,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
		15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,  0,  0,  0,  0,  0,
		 0, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
		41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
		 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
	};

//
//	エンコード base64 <- binary
//
//	return value = base64 charactor count
//
int b64_bin(
	QByteArray &b64,	// base64 buffer
	void *bin,      	// binary buffer
	int bin_count)  	// binary count
{
	long block;
	int i;

    b64.clear(); //空にする
	for (i = 0; bin_count - i * 3 >= 3; i += 1)
	{
		block = ((long)((unsigned char *)bin)[i * 3]     << 16)
		      + ((long)((unsigned char *)bin)[i * 3 + 1] <<  8)
		      +  (long)((unsigned char *)bin)[i * 3 + 2];

		b64.append(base64_binary[(block >> 18) & 0x3F]);
		b64.append(base64_binary[(block >> 12) & 0x3F]);
		b64.append(base64_binary[(block >>  6) & 0x3F]);
		b64.append(base64_binary[ block        & 0x3F]);
	}
	switch (bin_count - i * 3)
	{
	case 0:
		break;

	case 1:
		block = (long)((unsigned char *)bin)[i * 3];

		b64.append(base64_binary[(block >> 2) & 0x3F]);
		b64.append(base64_binary[(block << 4) & 0x3F]);
		b64.append('=');
		b64.append('=');
		break;

	case 2:
		block = ((long)((unsigned char *)bin)[i * 3] << 8)
		      +  (long)((unsigned char *)bin)[i * 3 + 1];

		b64.append(base64_binary[(block >> 10) & 0x3F]);
		b64.append(base64_binary[(block >>  4) & 0x3F]);
		b64.append(base64_binary[(block <<  2) & 0x3F]);
		b64.append('=');
		break;
	}

	return (bin_count + 2) / 3 * 4;
}

//
//	デコード binary <- base64
//
//	return value = binary byte count
//
int bin_b64(
	void *bin,              	// binary buffer
    QByteArray &b64,            // base64 buffer
	int b64_count)          	// base64 charactor count
{
	long block;
	int ii;
	int count = 0;
    int i = 0;

	for (ii = 0; ii * 4 < b64_count; ii += 1)
	{
		if (b64[i + 3] != '=')	// ****
		{
			block = ((long)binary_base64[b64[i]    ] << 18)
			      + ((long)binary_base64[b64[i + 1]] << 12)
			      + ((long)binary_base64[b64[i + 2]] <<  6)
			      +  (long)binary_base64[b64[i + 3]];
			i += 4;

			((char *)bin)[ii * 3]     = (char)(block >> 16);
			((char *)bin)[ii * 3 + 1] = (char)(block >> 8);
			((char *)bin)[ii * 3 + 2] = (char) block;
			count += 3;
		}
		else if (b64[i + 2] != '=')	// ***=
		{
			block = ((long)binary_base64[b64[i]    ] << 10)
			      + ((long)binary_base64[b64[i + 1]] <<  4)
			      + ((long)binary_base64[b64[i + 2]] >>  2);
			i += 4;

			((char *)bin)[ii * 3]     = (char)(block >> 8);
			((char *)bin)[ii * 3 + 1] = (char) block;
			count += 2;
		}
		else	// **==
		{
			block = ((long)binary_base64[b64[i]    ] << 2)
			      + ((long)binary_base64[b64[i + 1]] >> 4);
			i += 4;

			((char *)bin)[ii * 3] = (char)block;
			count += 1;
		}
	}

	return count;
}

//
//	base64(1 charactor) <- binary
//
//	it's abnormal Base64 (special use)
//
int b641_bin(
	char *b64,	// base64 buffer
	int bin)  	// binary data
{
	b64[0] = base64_binary[bin & 0x3F];

	return 1;
}

//
//	base64(2 charactor) <- binary
//
//	it's abnormal Base64 (special use)
//
int b642_bin(
	char *b64,	// base64 buffer
	int bin)  	// binary data
{
	b64[0] = base64_binary[(bin >> 6) & 0x3F];
	b64[1] = base64_binary[ bin       & 0x3F];

	return 2;
}

//
//	base64(4 charactor) <- binary
//
//	it's abnormal Base64 (special use)
//
int b644_bin(
	char *b64,	// base64 buffer
	int bin)  	// binary data
{
	b64[0] = base64_binary[(bin >> 18) & 0x3F];
	b64[1] = base64_binary[(bin >> 12) & 0x3F];
	b64[2] = base64_binary[(bin >>  6) & 0x3F];
	b64[3] = base64_binary[ bin        & 0x3F];

	return 4;
}

//
//	binary <- base64(1 charactor)
//
//	it's abnormal Base64 (special use)
//
int bin_b641(
	QByteArray &b64, int &i)	// base64 buffer
{
	int bin = binary_base64[*b64];
	i += 1;

	return bin;
}

//
//	binary <- base64(2 charactor)
//
//	it's abnormal Base64 (special use)
//
int bin_b642(
	QByteArray &b64, int &i)	// base64 buffer
{
	int bin = ((int)binary_base64[b64[0]] << 6)
	        +  (int)binary_base64[b64[1]];
	i += 2;

	return bin;
}

//
//	binary <- base64(4 charactor)
//
//	it's abnormal Base64 (special use)
//
int bin_b644(
	QByteArray &b64, int &i)	// base64 buffer
{
	long bin = ((int)binary_base64[b64[0]] << 18)
	         + ((int)binary_base64[b64[1]] << 12)
	         + ((int)binary_base64[b64[2]] << 6)
	         +  (int)binary_base64[b64[3]];
	i += 4;

	return bin;
}
