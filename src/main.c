/*
 * @Description: 线程池测试
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "pool.h"

// 任务函数 1：打印传入的整数
void *task_print(void *arg)
{
    int *num = (int *)arg;
    printf("thread[%lu] exec task, num = %d\n",
           (unsigned long)pthread_self(), *num);
    usleep(100 * 1000); // 模拟耗时 100ms
    return NULL;
}

int main(void)
{
    THREAD_POOL *pool = init_pool();
    if (NULL == pool)
    {
        return -1;
    }

    // 添加 20 个任务
    int i;
    for (i = 0; i < 20; i++)
    {
        int num = i;
        if (add_task(pool, task_print, &num, sizeof(num)) != 0)
        {
            printf("add_task %d failed\n", i);
        }
    }

    // 等待任务执行完（也可直接 destory_pool，它会等任务跑完）
    sleep(2);

    destory_pool(pool);
    printf("pool destroyed.\n");

    return 0;
}