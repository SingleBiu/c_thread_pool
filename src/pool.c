/*
 * @Description: 线程池代码（修复版）
 */
#include <stdio.h>
#include <stdlib.h>
#include "pool.h"

#define MAX_THREAD 8 // 线程池最大线程数

/**
 * @description: 线程函数
 */
void *func(void *arg)
{
    THREAD_POOL *pool = (THREAD_POOL *)arg;

    while (1)
    {
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);

        pthread_mutex_lock(&pool->mutex);

        // 无任务且未关机 -> 睡眠等待
        while (pool->task_len == 0 && pool->shutdown == 0)
        {
            pthread_cond_wait(&pool->cond, &pool->mutex);
        }

        // 关机 且 任务队列已空 -> 退出
        if (pool->shutdown == 1 && pool->task_len == 0)
        {
            pthread_mutex_unlock(&pool->mutex);
            pthread_exit(0);
        }

        // 取出队首任务
        TASK *t = pool->head->next;
        pool->head->next = t->next;
        t->next = NULL;
        pool->task_len--;

        pthread_mutex_unlock(&pool->mutex); // 之后无需访问共享资源

        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, NULL);

        // 执行任务函数
        t->task(t->arg);

        free(t->arg);
        free(t);
    }
}

/**
 * @description: 初始化线程池
 */
THREAD_POOL *init_pool(void)
{
    THREAD_POOL *pool = (THREAD_POOL *)malloc(sizeof(*pool));
    if (NULL == pool)
    {
        perror("malloc pool error");
        return NULL;
    }

    pool->task_len = 0;
    pool->shutdown = 0;
    pool->active_thread = 0;

    // 创建头结点，保证任务队列不为空
    pool->head = (TASK *)malloc(sizeof(TASK));
    if (NULL == pool->head)
    {
        free(pool);
        perror("malloc head error");
        return NULL;
    }
    pool->head->next = NULL;
    pool->head->task = NULL;
    pool->head->arg = NULL;
    pool->head->arg_len = 0;

    // 初始化锁与条件变量
    if (pthread_mutex_init(&pool->mutex, NULL) != 0)
    {
        perror("mutex init error");
        free(pool->head);
        free(pool);
        return NULL;
    }
    if (pthread_cond_init(&pool->cond, NULL) != 0)
    {
        perror("cond init error");
        pthread_mutex_destroy(&pool->mutex);
        free(pool->head);
        free(pool);
        return NULL;
    }

    // 线程 id 数组（注意 sizeof(pthread_t)，不是 sizeof(pthread_t *)）
    pool->p_id = (pthread_t *)malloc(sizeof(pthread_t) * MAX_THREAD);
    if (NULL == pool->p_id)
    {
        perror("malloc p_id error");
        pthread_cond_destroy(&pool->cond);
        pthread_mutex_destroy(&pool->mutex);
        free(pool->head);
        free(pool);
        return NULL;
    }

    int i;
    int j = 0; // 成功创建次数

    for (i = 0; i < MAX_THREAD; i++)
    {
        if (pthread_create(&pool->p_id[j], NULL, func, pool) == 0)
        {
            printf("success created thread[%d] pid = %lu\n",
                   j, (unsigned long)pool->p_id[j]);
            j++;
            pool->active_thread++;
        }
        else
        {
            perror("pthread_create error");
        }
    }

    return pool;
}

/**
 * @description: 添加任务
 */
int add_task(THREAD_POOL *pool, void *(*func)(void *), void *arg, int arg_len)
{
    if (NULL == pool || NULL == func)
    {
        return -1;
    }

    TASK *new_node = (TASK *)malloc(sizeof(TASK));
    if (NULL == new_node)
    {
        perror("malloc task error");
        return -1;
    }

    new_node->task = func;

    if (arg_len > 0 && arg != NULL)
    {
        new_node->arg = malloc(arg_len);
        if (NULL == new_node->arg)
        {
            perror("malloc arg error");
            free(new_node);
            return -1;
        }
        memcpy(new_node->arg, arg, arg_len);
        new_node->arg_len = arg_len;
    }
    else
    {
        new_node->arg = NULL;
        new_node->arg_len = 0;
    }

    new_node->next = NULL;

    pthread_mutex_lock(&pool->mutex);

    // 尾插
    TASK *task = pool->head;
    while (NULL != task->next)
    {
        task = task->next;
    }
    task->next = new_node;
    pool->task_len++;

    pthread_cond_signal(&pool->cond); // 唤醒一个线程

    pthread_mutex_unlock(&pool->mutex);

    return 0;
}

/**
 * @description: 销毁线程池（保证剩余任务执行完毕后再回收线程）
 */
int destory_pool(THREAD_POOL *pool)
{
    if (NULL == pool)
    {
        return -1;
    }

    // 加锁修改 shutdown 并广播
    pthread_mutex_lock(&pool->mutex);
    pool->shutdown = 1;
    pthread_cond_broadcast(&pool->cond);
    pthread_mutex_unlock(&pool->mutex);

    // 回收所有线程
    int i;
    for (i = 0; i < pool->active_thread; i++)
    {
        pthread_join(pool->p_id[i], NULL);
        printf("joined thread[%d] pid = %lu\n",
               i, (unsigned long)pool->p_id[i]);
    }

    // 释放队列中残留任务（正常情况下应为空，防御性释放）
    pthread_mutex_lock(&pool->mutex);
    TASK *t = pool->head->next;
    while (NULL != t)
    {
        TASK *next = t->next;
        free(t->arg);
        free(t);
        t = next;
    }
    pool->head->next = NULL;
    pool->task_len = 0;
    pthread_mutex_unlock(&pool->mutex);

    // 释放资源
    pthread_cond_destroy(&pool->cond);
    pthread_mutex_destroy(&pool->mutex);
    free(pool->p_id);
    free(pool->head);
    free(pool);

    return 0;
}