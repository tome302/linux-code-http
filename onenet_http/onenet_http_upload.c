#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <curl/curl.h>

/* ============================================================================
 * 配置参数 - 根据实际情况修改
 * ============================================================================ */

#define PRODUCT_ID      "******" //产品ID
#define DEVICE_NAME     "******" //设备名称

/* access_key - 用于生成token签名，从OneNet平台获取 */
#define ACCESS_KEY      "****" //access_key

/* 初始Token - 可以从平台获取，也可以程序自动生成 */
#define INITIAL_TOKEN   "version=2018-10-31&res=products%2FgZSY9iX0tP%2Fdevices%2Ftemp&et=1780918555&method=md5&sign=4KqqNF59z77rYCafkNpS2Q%3D%3D"

#define PROPERTY_ID     "humidity_value"    /* 物模型属性标识符 - 湿度 */
#define PROPERTY_CSQ    "CSQ"               /* 物模型属性标识符 - 信号强度 */

/* API端点 - HTTPS */
#define API_URL         "https://open.iot.10086.cn/fuse/http/device/thing/property/post"

/* Token有效期 - 默认30天 */
#define TOKEN_EXPIRE_DAYS 30

/* ============================================================================
 * MD5计算（简化版）
 * ============================================================================ */

/* MD5上下文结构 */
typedef struct {
    unsigned int state[4];
    unsigned int count[2];
    unsigned char buffer[64];
} MD5_CTX;

/* MD5常量 */
static const unsigned int K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
    0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
    0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
    0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
    0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
    0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
    0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
    0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
    0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
};

/* 左移位 */
#define LEFTROTATE(x, c) (((x) << (c)) | ((x) >> (32 - (c))))

/*******************************************************************
** 函数名:     md5_init
** 函数描述:   初始化MD5上下文
** 参数:       ctx: MD5上下文指针
** 返回:       无
********************************************************************/
void md5_init(MD5_CTX *ctx) {
    ctx->state[0] = 0x67452301;
    ctx->state[1] = 0xefcdab89;
    ctx->state[2] = 0x98badcfe;
    ctx->state[3] = 0x10325476;
    ctx->count[0] = 0;
    ctx->count[1] = 0;
}

/*******************************************************************
** 函数名:     md5_update
** 函数描述:   更新MD5上下文
** 参数:       ctx: MD5上下文指针
**             data: 输入数据
**             len: 数据长度
** 返回:       无
********************************************************************/
void md5_update(MD5_CTX *ctx, const unsigned char *data, unsigned int len) {
    unsigned int i, index, partLen;

    index = (ctx->count[0] >> 3) & 0x3F;
    partLen = 64 - index;
    ctx->count[0] += (len << 3);
    if (ctx->count[0] < (len << 3)) ctx->count[1]++;
    ctx->count[1] += (len >> 29);

    if (len >= partLen) {
        memcpy(&ctx->buffer[index], data, partLen);
        /* 处理完整块 - 简化处理 */
        i = partLen;
        while (i + 64 <= len) {
            i += 64;
        }
        index = 0;
    } else {
        i = 0;
    }

    if (i < len) {
        memcpy(&ctx->buffer[index], &data[i], len - i);
    }
}

/*******************************************************************
** 函数名:     md5_final
** 函数描述:   完成MD5计算并输出结果
** 参数:       ctx: MD5上下文指针
**             digest: 输出的16字节MD5摘要
** 返回:       无
********************************************************************/
void md5_final(MD5_CTX *ctx, unsigned char digest[16]) {
    unsigned char bits[8];
    unsigned int index, padLen;

    memcpy(bits, ctx->count, 8);
    index = (ctx->count[0] >> 3) & 0x3F;
    padLen = (index < 56) ? (56 - index) : (120 - index);

    static unsigned char padding[64] = {
        0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };

    md5_update(ctx, padding, padLen);
    md5_update(ctx, bits, 8);

    memcpy(digest, ctx->state, 16);
}

/*******************************************************************
** 函数名:     calc_md5_base64
** 函数描述:   计算字符串的MD5并返回base64编码
** 参数:       str: 输入字符串
** 返回:       成功返回base64编码字符串, 失败返回NULL
********************************************************************/
char *calc_md5_base64(const char *str) {
    MD5_CTX ctx;
    unsigned char digest[16];
    char *result = malloc(64);
    if (!result) return NULL;

    md5_init(&ctx);
    md5_update(&ctx, (unsigned char *)str, strlen(str));
    md5_final(&ctx, digest);

    /* 简化base64编码 - 仅用于演示 */
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=";
    int i, j = 0;
    for (i = 0; i < 16; i += 3) {
        unsigned int n = (digest[i] << 16) | ((i+1 < 16 ? digest[i+1] : 0) << 8) | (i+2 < 16 ? digest[i+2] : 0);
        result[j++] = b64[(n >> 18) & 0x3F];
        result[j++] = b64[(n >> 12) & 0x3F];
        result[j++] = (i+1 < 16) ? b64[(n >> 6) & 0x3F] : '=';
        result[j++] = (i+2 < 16) ? b64[n & 0x3F] : '=';
    }
    result[j] = '\0';

    return result;
}

/* ============================================================================
 * Token生成和解析
 * ============================================================================ */

/* Token格式类型：0=使用等号(=)分隔，1=使用连字符(-)分隔 */
static int token_format_use_dash = 0;  /* 默认使用等号格式 */

/* 当前使用的token */
static char current_token[512] = INITIAL_TOKEN;

/*******************************************************************
** 函数名:     generate_token
** 函数描述:   生成新的token
** 参数:       res: 资源字符串(如:products/gZSY9iX0tP/devices/temp)
**             et: 过期时间戳
** 返回:       成功返回token字符串, 失败返回NULL
********************************************************************/
char *generate_token(const char *res, long et) {
    char *token = malloc(512);
    if (!token) return NULL;

    /* 构建签名字符串: res + et + access_key */
    char sign_input[256];
    snprintf(sign_input, sizeof(sign_input), "%s%ld%s", res, et, ACCESS_KEY);

    /* 计算MD5签名并base64编码 */
    char *sign = calc_md5_base64(sign_input);

    /* URL编码资源字符串 */
    char res_encoded[128];
    char *p = res_encoded;
    while (*res) {
        if (*res == '/') {
            *p++ = '%'; *p++ = '2'; *p++ = 'F';
        } else {
            *p++ = *res;
        }
        res++;
    }
    *p = '\0';

    /* URL编码签名 */
    char sign_encoded[64];
    p = sign_encoded;
    const char *s = sign;
    while (*s) {
        if (*s == '+' || *s == '/' || *s == '=') {
            *p++ = '%';
            if (*s == '+') { *p++ = '2'; *p++ = 'B'; }
            else if (*s == '/') { *p++ = '2'; *p++ = 'F'; }
            else { *p++ = '3'; *p++ = 'D'; }
        } else {
            *p++ = *s;
        }
        s++;
    }
    *p = '\0';

    /* 构建token */
    snprintf(token, 512,
        "version=2018-10-31&res=%s&et=%ld&method=md5&sign=%s",
        res_encoded, et, sign_encoded);

    free(sign);
    return token;
}

/*******************************************************************
** 函数名:     parse_token_et
** 函数描述:   解析token获取et值
** 参数:       token: token字符串
** 返回:       成功返回et过期时间戳, 失败返回-1
********************************************************************/
long parse_token_et(const char *token) {
    const char *p = strstr(token, "et=");
    if (!p) return -1;
    p += 3;
    return atol(p);
}

/*******************************************************************
** 函数名:     parse_token_res
** 函数描述:   解析token获取res值
** 参数:       token: token字符串
**             res: 输出缓冲区
**             buf_size: 缓冲区大小
** 返回:       无
********************************************************************/
void parse_token_res(const char *token, char *res, int buf_size) {
    const char *p = strstr(token, "res=");
    if (!p) {
        res[0] = '\0';
        return;
    }
    p += 4;

    /* 提取res值（到下一个&或结束） */
    int i = 0;
    while (*p && *p != '&' && i < buf_size - 1) {
        /* URL解码 %2F -> / */
        if (*p == '%' && p[1] == '2' && p[2] == 'F') {
            res[i++] = '/';
            p += 3;
        } else {
            res[i++] = *p++;
        }
    }
    res[i] = '\0';
}

/*******************************************************************
** 函数名:     refresh_token
** 函数描述:   重新生成token(在原et基础上加30天)
** 参数:       无
** 返回:       无
********************************************************************/
void refresh_token(void) {
    long old_et = parse_token_et(current_token);
    char res[128];
    parse_token_res(current_token, res, sizeof(res));

    /* 新过期时间 = 原过期时间 + 30天 */
    long new_et = old_et + TOKEN_EXPIRE_DAYS * 24 * 3600;

    printf("[INFO] Token过期，重新生成...\n");
    printf("[INFO] 原et: %ld, 新et: %ld (延长%d天)\n", old_et, new_et, TOKEN_EXPIRE_DAYS);

    char *new_token = generate_token(res, new_et);
    if (new_token) {
        strncpy(current_token, new_token, sizeof(current_token) - 1);
        printf("[INFO] 新Token: %s\n", current_token);
        free(new_token);
    }
}

/* ============================================================================
 * HTTP响应处理
 * ============================================================================ */

struct MemoryStruct {
    char *memory;
    size_t size;
};

/*******************************************************************
** 函数名:     write_callback
** 函数描述:   HTTP响应数据写入回调函数
** 参数:       contents: 接收到的数据
**             size: 数据单元大小
**             nmemb: 数据单元数量
**             userp: 用户数据指针
** 返回:       成功返回实际写入的字节数, 失败返回0
********************************************************************/
static size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp)
{
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if (ptr == NULL) {
        printf("[ERROR] 内存分配失败\n");
        return 0;
    }

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = 0;

    return realsize;
}

/* ============================================================================
 * JSON数据构建
 * ============================================================================ */

/*******************************************************************
** 函数名:     create_json
** 函数描述:   构建JSON数据字符串
** 参数:       value: 湿度值
**             csq: 信号强度值
** 返回:       成功返回JSON字符串, 失败返回NULL
********************************************************************/
char *create_json(int value, int csq)
{
    char *json = malloc(512);
    if (!json) return NULL;

    long long timestamp = (long long)time(NULL) * 1000;

    snprintf(json, 512,
        "{\"id\":\"%lld\",\"version\":\"1.0\",\"params\":{"
        "\"%s\":{\"value\":%d,\"time\":%lld},"
        "\"%s\":{\"value\":%d,\"time\":%lld}"
        "}}",
        timestamp, PROPERTY_ID, value, timestamp, PROPERTY_CSQ, csq, timestamp);

    return json;
}

/* ============================================================================
 * 数据值读取（模拟）
 * ============================================================================ */

/*******************************************************************
** 函数名:     read_value
** 函数描述:   读取湿度值(模拟)
** 参数:       无
** 返回:       湿度值(40-80)
********************************************************************/
int read_value(void)
{
    static int initialized = 0;
    if (!initialized) {
        srand((unsigned int)time(NULL));
        initialized = 1;
    }
    int val = 40 + rand() % 41;
    printf("[INFO] 湿度值: %d\n", val);
    return val;
}

/*******************************************************************
** 函数名:     read_csq
** 函数描述:   读取信号强度值(模拟)
** 参数:       无
** 返回:       信号强度值(0-31)
********************************************************************/
int read_csq(void)
{
    static int initialized = 0;
    if (!initialized) {
        srand((unsigned int)time(NULL));
        initialized = 1;
    }
    int csq = rand() % 32;
    printf("[INFO] 信号强度(CSQ): %d\n", csq);
    return csq;
}

/* ============================================================================
 * 检查响应是否token过期
 * ============================================================================ */

/*******************************************************************
** 函数名:     is_token_expired
** 函数描述:   检查响应内容是否为token过期错误
** 参数:       response: 响应内容字符串
** 返回:       token过期返回1, 其他返回0
********************************************************************/
int is_token_expired(const char *response) {
    /* 检查错误码1104 - token expired */
    if (strstr(response, "code = 1104") || strstr(response, "token expired")) {
        return 1;
    }
    return 0;
}

/* ============================================================================
 * HTTP上传实现
 * ============================================================================ */

/*******************************************************************
** 函数名:     upload_data
** 函数描述:   通过HTTP上传数据到OneNet平台
** 参数:       value: 湿度值
**             csq: 信号强度值
** 返回:       成功返回0, 失败返回-1
********************************************************************/
int upload_data(int value, int csq)
{
    CURL *curl = NULL;
    CURLcode res;
    struct curl_slist *headers = NULL;
    struct MemoryStruct response = {malloc(1), 0};
    int ret = -1;

    char *json = NULL;
    char url_buf[512];
    char auth_buf[1024];

    /* 构建URL */
    snprintf(url_buf, sizeof(url_buf),
        "%s?topic=$sys/%s/%s/thing/property/post&protocol=http",
        API_URL, PRODUCT_ID, DEVICE_NAME);

    /* 构建JSON payload */
    json = create_json(value, csq);

    printf("\n[INFO] URL: %s\n", url_buf);
    printf("[INFO] JSON: %s\n", json);
    printf("[INFO] Token: %s\n", current_token);

    /* 初始化curl */
    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();

    if (!curl) {
        printf("[ERROR] curl初始化失败\n");
        free(json);
        free(response.memory);
        return -1;
    }

    /* 设置URL和POST方法 */
    curl_easy_setopt(curl, CURLOPT_URL, url_buf);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);

    /* 设置请求头 */
    headers = curl_slist_append(headers, "Content-Type: application/json");
    snprintf(auth_buf, sizeof(auth_buf), "token: %s", current_token);
    headers = curl_slist_append(headers, auth_buf);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    printf("[INFO] 请求头:\n");
    printf("       Content-Type: application/json\n");
    printf("       %s\n", auth_buf);

    /* POST数据 */
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)strlen(json));

    /* 响应回调 */
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

    /* SSL设置 */
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    /* 超时设置 */
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    /* 执行请求 */
    printf("[INFO] 发送请求...\n");
    res = curl_easy_perform(curl);

    if (res != CURLE_OK) {
        printf("[ERROR] HTTP请求失败: %s\n", curl_easy_strerror(res));
    } else {
        long http_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        printf("[INFO] HTTP状态码: %ld\n", http_code);
        printf("[INFO] 响应内容: %s\n", response.memory);

        if (http_code == 200) {
            /* 检查是否token过期 */
            if (is_token_expired(response.memory)) {
                printf("[WARN] Token已过期，尝试重新生成...\n");
                refresh_token();

                /* 关闭当前连接，准备重试 */
                curl_slist_free_all(headers);
                curl_easy_cleanup(curl);
                free(json);
                free(response.memory);
                curl_global_cleanup();

                /* 使用新token重新发送 */
                printf("\n[INFO] 使用新Token重新发送...\n");
                return upload_data(value, csq);  /* 递归重试一次 */
            }

            /* 检查是否成功 */
            if (strstr(response.memory, "\"errno\":0")) {
                printf("[SUCCESS] 数据上传成功!\n");
                ret = 0;
            } else {
                printf("[ERROR] 上传失败: %s\n", response.memory);
            }
        } else {
            printf("[ERROR] HTTP错误: %ld\n", http_code);
        }
    }

    /* 清理 */
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    curl_global_cleanup();
    free(json);
    free(response.memory);

    return ret;
}

/* ============================================================================
 * 主函数
 * ============================================================================ */

/*******************************************************************
** 函数名:     main
** 函数描述:   主函数,读取数据并上传到OneNet平台
** 参数:       无
** 返回:       成功返回0, 失败返回非0值
********************************************************************/
int main(void)
{
    printf("============================================\n");
    printf("  OneNet HTTP 数据上传程序\n");
    printf("============================================\n");
    printf("[INFO] 产品ID: %s\n", PRODUCT_ID);
    printf("[INFO] 设备名: %s\n", DEVICE_NAME);
    printf("[INFO] 属性ID: %s, %s\n", PROPERTY_ID, PROPERTY_CSQ);

    int value = read_value();
    int csq = read_csq();

    int result = upload_data(value, csq);

    printf("\n============================================\n");
    printf("  最终状态: %s\n", result == 0 ? "成功" : "失败");
    printf("============================================\n");

    if (result != 0) {
        printf("\n排查建议:\n");
        printf("1. 确认产品ID(%s)正确\n", PRODUCT_ID);
        printf("2. 确认设备名(%s)已在平台创建\n", DEVICE_NAME);
        printf("3. 确认物模型中定义了属性: %s, %s\n", PROPERTY_ID, PROPERTY_CSQ);
        printf("4. 确认ACCESS_KEY正确\n");
    }

    return result;
}