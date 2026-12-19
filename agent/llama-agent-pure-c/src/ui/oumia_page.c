/* Oumia.c - 页面渲染实现
 * 从 page_data.h 的分段字符串还原完整 HTML，顺序写入输出流。 */
#include "oumia_page.h"
#include "page_data.h"

static size_t write_lines(oumia_writer_t *writer, const char *const *lines) {
    size_t total = 0;
    if (writer == NULL || lines == NULL) return 0;
    for (size_t i = 0; lines[i] != NULL; ++i) {
        const char *p = lines[i];
        while (*p != '\0') {
            if (fputc((unsigned char)*p, writer) == EOF) return total;
            ++p; ++total;
        }
    }
    return total;
}

int oumia_page_render_head(oumia_writer_t *writer) {
    if (writer == NULL) return -1;
    write_lines(writer, OUMIA_PAGE_HEAD);
    return 0;
}

int oumia_page_render_body(oumia_writer_t *writer) {
    if (writer == NULL) return -1;
    write_lines(writer, OUMIA_PAGE_BODY);
    return 0;
}

int oumia_page_render_script(oumia_writer_t *writer) {
    if (writer == NULL) return -1;
    write_lines(writer, OUMIA_PAGE_SCRIPT);
    return 0;
}

int oumia_page_render(oumia_writer_t *writer) {
    if (writer == NULL) return -1;
    write_lines(writer, OUMIA_PAGE_HEAD);
    write_lines(writer, OUMIA_PAGE_BODY);
    write_lines(writer, OUMIA_PAGE_SCRIPT);
    return 0;
}

size_t oumia_page_size(void) {
    size_t total = 0;
    const char *const *segs[3] = {
        OUMIA_PAGE_HEAD, OUMIA_PAGE_BODY, OUMIA_PAGE_SCRIPT
    };
    for (int s = 0; s < 3; ++s) {
        for (size_t i = 0; segs[s][i] != NULL; ++i) {
            const char *p = segs[s][i];
            while (*p != '\0') { ++total; ++p; }
        }
    }
    return total;
}

int oumia_page_write_file(const char *path) {
    if (path == NULL) return oumia_page_render(stdout);
    FILE *f = fopen(path, "wb");
    if (f == NULL) return -1;
    int rc = oumia_page_render(f);
    if (fclose(f) != 0) return -1;
    return rc;
}
