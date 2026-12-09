// base64.h
//
//	Base64
//
//	2024/01/07	h.sumi
//	2024/01/08	h.sumi
//	2025/08/04	h.sumi
//	2025/08/11	m.ashida
//	2025/08/18	h.sumi
//

#ifndef	__BASE64_H__
#define	__BASE64_H__

#include <QApplication>

	int b64_bin(QByteArray &, void *,  int);
    int bin_b64(void *, QByteArray &, int);
    // int b641_bin(char *, int);
    // int b642_bin(char *, int);
    // int b644_bin(char *, int);
    // int bin_b641(QByteArray &, int &);
    // int bin_b642(QByteArray &, int &);
    // int bin_b644(QByteArray &, int &);

#endif
