/***********************************************************
*	文件名:	buffer.h
*	描  述:	缓冲器
*	时  间:	2022-10-12
*	作  者:	CQ
***********************************************************/

#include "buffer.h"
#include "string.h"

/**********************************************************
*	函数名: BUF_IsFull
*	描  述: 返回队列是否已满
*	时  间: 2022-10-10
*	作  者: CQ
*	参  数: none
**********************************************************/
uint8_t BUF_IsFull(BUFFER_T *handle)
{
    return (((handle->head + 1) % BUFFER_NODE_SIZE) == handle->tail);
}

/**********************************************************
*	函数名:	BUF_IsEmpty
*	描  述:	返回队列是否为空
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
uint8_t BUF_IsEmpty(BUFFER_T *handle)
{
    return (handle->tail == handle->head);
}

/**********************************************************
*	函数名:	BUF_GetIdleNode
*	描  述:	返回队列空闲节点
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
BUFFER_NODE_T *BUF_GetIdleNode(BUFFER_T *handle)
{
    return &(handle->node[handle->head]);
}

/**********************************************************
*	函数名:	BUF_PushDone
*	描  述:	完成入列
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void BUF_PushDone(BUFFER_T *handle)
{
    handle->head = (handle->head + 1) % BUFFER_NODE_SIZE;
}

/**********************************************************
*	函数名:	BUF_GerDataNode
*	描  述:	获取buf里的数据节点
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
BUFFER_NODE_T *BUF_GerDataNode(BUFFER_T *handle)
{
    return &(handle->node[handle->tail]);
}

/**********************************************************
*	函数名:	BUF_PopDone
*	描  述:	完成出列
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void BUF_PopDone(BUFFER_T *handle)
{
    handle->tail = (handle->tail + 1) % BUFFER_NODE_SIZE;
}

/**********************************************************
*	函数名:	BUF_PushDone
*	描  述:	出列
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
uint16_t BUF_Pop(BUFFER_T *handle, uint8_t *data)
{
    if(BUF_IsEmpty(handle))
    {
        return 0;
    }

    BUFFER_NODE_T *node;

    node = &(handle->node[handle->tail]);

    memcpy(data, node->data, node->length);

    handle->tail = (handle->tail + 1) % BUFFER_NODE_SIZE;

    return node->length;
}

/**********************************************************
*	函数名:	BUF_PushDone
*	描  述:	出列
*	时  间:	2022-10-10
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void BUF_Push(BUFFER_T *handle, uint16_t length, uint8_t *data)
{
    if(length <= 0)
    {
        return ;
    }
    if(!BUF_IsFull(handle))
    {
        BUFFER_NODE_T * txNode = BUF_GetIdleNode(handle);

        memcpy(txNode->data, data, length);

        txNode->length = length;

        BUF_PushDone(handle);
    }

}


