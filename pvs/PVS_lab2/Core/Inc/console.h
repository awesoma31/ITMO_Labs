#ifndef CONSOLE_H
#define CONSOLE_H

#ifndef CONSOLE_LINE_MAX
#define CONSOLE_LINE_MAX 64u
#endif

void console_init(void);
void console_task(void);

#endif /* CONSOLE_H */
