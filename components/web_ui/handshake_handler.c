/*
 * components/web_ui/handshake_handler.c
 *
 * HTTP handler that reads the captured‐handshake file from SPIFFS
 * (or LittleFS) and returns its contents as a hex‐dump in plain‐text.
 *
 * Place this file under components/web_ui/ so that it’s compiled as part
 * of the web_ui component.
 */

#include "esp_http_server.h"
#include "esp_spiffs.h"      // or #include "esp_vfs_littlefs.h" if using LittleFS
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

#define HANDSHAKE_PATH      "/spiffs/handshake.cap"
#define MAX_CHUNK_SIZE      1024   // how many bytes to read at once

/**
 * @brief  Helper: send a single line of hex for a buffer chunk.
 */
static esp_err_t send_hex_chunk(httpd_req_t *req, const uint8_t *buf, size_t len) {
    char line[3 * MAX_CHUNK_SIZE + 1];  // each byte as “XX ” plus NUL
    size_t out_idx = 0;

    for (size_t i = 0; i < len; i++) {
        // Convert one byte to two‐digit hex + space
        int n = snprintf(&line[out_idx], 4, "%02X ", buf[i]);
        if (n < 0) {
            return ESP_FAIL;
        }
        out_idx += n;
    }
    line[out_idx] = '\0';
    return httpd_resp_send_chunk(req, line, out_idx);
}

/**
 * @brief  HTTP GET handler for “/view_handshake”. Reads the handshake file
 * and streams it to the client as “text/plain”. Clients (our index.html) will
 * perform a fetch() to embed it under a <pre> block.
 */
static esp_err_t handshake_get_handler(httpd_req_t *req) {
    int fd = open(HANDSHAKE_PATH, O_RDONLY);
    if (fd < 0) {
        // If file not found or error, return 204 (No Content)
        httpd_resp_set_status(req, "204 No Content");
        httpd_resp_send_str(req, NULL);
        return ESP_OK;
    }

    // Send headers
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");  // allow JS fetch

    uint8_t *read_buf = malloc(MAX_CHUNK_SIZE);
    if (!read_buf) {
        close(fd);
        httpd_resp_set_status(req, "500 Internal Server Error");
        httpd_resp_send_str(req, "Memory allocation failed");
        return ESP_FAIL;
    }

    ssize_t bytes_read;
    while ((bytes_read = read(fd, read_buf, MAX_CHUNK_SIZE)) > 0) {
        send_hex_chunk(req, read_buf, bytes_read);
    }
    free(read_buf);
    close(fd);

    httpd_resp_send_chunk(req, NULL, 0);  // signal response completion
    return ESP_OK;
}

/**
 * @brief  Register the URI /view_handshake with the HTTP server.
 * Call this from your main server‐init code.
 */
esp_err_t register_handshake_uri(httpd_handle_t server) {
    httpd_uri_t uri = {
        .uri       = "/view_handshake",
        .method    = HTTP_GET,
        .handler   = handshake_get_handler,
        .user_ctx  = NULL
    };
    return httpd_register_uri_handler(server, &uri);
}
