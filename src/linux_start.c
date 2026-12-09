/* Only for the libc-free test build: real programs get _start from libc. */
int main(void);
void _start(void)
{
    register long a0 asm("a0") = main();
    register long a7 asm("a7") = 93; /* exit */
    asm volatile("ecall" :: "r"(a0), "r"(a7));
    for (;;) {}
}
