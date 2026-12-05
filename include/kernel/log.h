#ifndef DESKTOPOS_LOG_H
#define DESKTOPOS_LOG_H
typedef enum { LOG_DEBUG, LOG_INFO, LOG_WARN, LOG_ERROR, LOG_FATAL } log_level_t;
void log_init(void);
void log_write(log_level_t level, const char *message);
void klogf(log_level_t level, const char *format, ...);
void panic(const char *message) __attribute__((noreturn));
#endif
