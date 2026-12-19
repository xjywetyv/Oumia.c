/* Oumia.c - 页面渲染公共接口 */
#ifndef OUMIA_PAGE_H
#define OUMIA_PAGE_H

#include <stdio.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 页面输出目标：调用方提供 FILE*，可为 stdout 或文件流。 */
typedef FILE oumia_writer_t;

/* 渲染完整页面到 writer。返回 0 成功，-1 写入失败。 */
int oumia_page_render(oumia_writer_t *writer);

/* 分段渲染接口：按需单独输出某一段，便于嵌入到其他服务/模板。 */
int oumia_page_render_head(oumia_writer_t *writer);
int oumia_page_render_body(oumia_writer_t *writer);
int oumia_page_render_script(oumia_writer_t *writer);

/* 计算完整页面字节数（不含结尾额外字符）。 */
size_t oumia_page_size(void);

/* 便捷函数：把页面写入指定路径；path 为 NULL 时输出到 stdout。 */
int oumia_page_write_file(const char *path);

#ifdef __cplusplus
}
#endif

#endif /* OUMIA_PAGE_H */
