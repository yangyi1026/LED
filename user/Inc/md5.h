/******************************************************************************

                  版权所有 (C), 2018-2030, 江苏德和万帮新能源技术有限公司

 ******************************************************************************
  文 件 名   :md5.h
  版 本 号   : 初稿
  作    者   :
  生成日期   : 2021年8月2日
  最近修改   :
  功能描述   :
  函数列表   :
  修改历史   :
******************************************************************************/

#ifndef __MD5_H__
#define __MD5_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    unsigned int count[2];
    unsigned int state[4];
    unsigned char buffer[64];
		unsigned char digest[16];
}MD5_CTX;

 
#define F(x,y,z) ((x & y) | (~x & z))
#define G(x,y,z) ((x & z) | (y & ~z))
#define H(x,y,z) (x^y^z)
#define I(x,y,z) (y ^ (x | ~z))

#define ROTATE_LEFT(x,n) ((x << n) | (x >> (32-n)))

#define FF(a,b,c,d,x,s,ac) \
					{ \
          a += F(b,c,d) + x + ac; \
          a = ROTATE_LEFT(a,s); \
          a += b; \
          }

#define GG(a,b,c,d,x,s,ac) \
          { \
          a += G(b,c,d) + x + ac; \
          a = ROTATE_LEFT(a,s); \
          a += b; \
          }

#define HH(a,b,c,d,x,s,ac) \
          { \
          a += H(b,c,d) + x + ac; \
          a = ROTATE_LEFT(a,s); \
          a += b; \
          }

#define II(a,b,c,d,x,s,ac) \
          { \
          a += I(b,c,d) + x + ac; \
          a = ROTATE_LEFT(a,s); \
          a += b; \
          }                                            

void MD5Init(MD5_CTX *context);

void MD5Update(MD5_CTX *context,unsigned char *input,unsigned int inputlen);

void MD5Final(MD5_CTX *context);


#ifdef __cplusplus
}
#endif

#endif
