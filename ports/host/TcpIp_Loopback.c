/**
 * @file TcpIp_Loopback.c
 * @module TcpIp_Loopback
 * @brief Loopback engine of the host for the TCP/IP abstraction.
 * @description
 *   Sockets in memory, handed to TcpIp through `TcpIp_LoopbackEngine`. A
 *   TCP connection is an engine socket paired with a tester socket; a UDP
 *   datagram is queued on the engine socket bound to the port. Events
 *   (connected, accepted, closed, received) are raised in
 *   `TcpIp_Loop_EngineMainFunction`, so the test drives the ECU with
 *   TcpIp_MainFunction, as on the target.
 * @copyright Copyright (c) 2026 Ren Ji (ren.ji). Licensed under the Apache License, Version 2.0.
 * @author ren.ji
 * @version 0.1.0
 * @misra MISRA C:2012 compliant. Deviations: none.
 */
#include "Std_Types.h"
#include "TcpIp_Types.h"
#include "TcpIp_Loopback.h"

#define LOOP_MAX_SOCKETS        (16U)
#define LOOP_MAX_TESTERS        (8U)
#define LOOP_RX_SIZE            (1024U)
#define LOOP_RX_CHUNK           (256U)
#define LOOP_NO_PEER            (-1)
#define LOOP_PORT_ANY           (0U)

/* State of an engine socket. */
typedef enum
{
    LOOP_FREE = 0,
    LOOP_BOUND,       /* Bound, no peer. */
    LOOP_LISTEN,      /* TCP listening. */
    LOOP_CONNECTING,  /* TCP connection started; the event is pending. */
    LOOP_CONNECTED,   /* TCP connected; peer is a tester socket. */
    LOOP_CLOSING     /* Close requested; the event is pending. */
} Loop_StateType;

typedef struct
{
    boolean Used;
    Loop_StateType State;
    TcpIp_SocketDomainType Domain;
    TcpIp_ProtocolType Protocol;
    uint16 Port;                 /* Local port, host byte order. */
    uint16 MaxConnections;      /* Accepts the listening socket holds at most. */
    uint16 RemotePort;           /* Port of the peer. */
    sint8 Peer;                   /* Tester socket, LOOP_NO_PEER for none. */
    TcpIp_SockAddrInetType Remote;
    uint16 RxHead;               /* Bytes consumed of the receive queue. */
    uint16 RxLen;                /* Bytes in the receive queue. */
    uint8 Rx[LOOP_RX_SIZE];
} Loop_SocketType;

typedef struct
{
    boolean Used;
    uint16 Port;                 /* Port of the tester, host byte order. */
    uint8 Socket;                /* Engine socket, TCPIP_ENGINE_INVALID_HANDLE for none. */
    uint16 RxHead;
    uint16 RxLen;
    uint8 Rx[LOOP_RX_SIZE];
} Loop_TesterType;

static Loop_SocketType Loop_Sockets[LOOP_MAX_SOCKETS];
static Loop_TesterType Loop_Testers[LOOP_MAX_TESTERS];

/* Address of the tester on the loopback wire. */
static const uint8 Loop_TesterAddr[4] = {127U, 0U, 0U, 1U};

/**
 * @brief Build the address of a tester socket.
 * @param[in] Tester Tester socket.
 * @param[out] AddrPtr Address: tester address and the port of the socket.
 * @return void
 */
static void Loop_TesterAddrOf(TcpIp_LoopTesterType Tester, TcpIp_SockAddrInetType * AddrPtr)
{
    uint8 Index;

    AddrPtr->Domain = TCPIP_AF_INET;
    AddrPtr->Port = Loop_Testers[Tester].Port;
    for (Index = 0U; Index < TCPIP_IP_ADDR_LEN; Index++)
    {
        AddrPtr->Addr[Index] = (Index < 4U) ? Loop_TesterAddr[Index] : 0U;
    }
}

/**
 * @brief Queue data on an engine socket.
 * @param[in,out] Sock Socket that receives.
 * @param[in] Data Data to queue.
 * @param[in] Length Number of bytes.
 * @return E_OK when the data fits, E_NOT_OK otherwise.
 */
static Std_ReturnType Loop_Queue(Loop_SocketType * Sock, const uint8 * Data, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;

    if ((uint32)Sock->RxLen + (uint32)Length <= LOOP_RX_SIZE)
    {
        uint16 Index;

        for (Index = 0U; Index < Length; Index++)
        {
            Sock->Rx[(uint16)(Sock->RxHead + Sock->RxLen + Index) % LOOP_RX_SIZE] = Data[Index];
        }
        Sock->RxLen = (uint16)(Sock->RxLen + Length);
        Result = E_OK;
    }
    return Result;
}

/**
 * @brief Queue data on a tester socket.
 * @param[in,out] Tester Socket that receives.
 * @param[in] Data Data to queue.
 * @param[in] Length Number of bytes.
 * @return E_OK when the data fits, E_NOT_OK otherwise.
 */
static Std_ReturnType Loop_QueueTester(Loop_TesterType * Tester, const uint8 * Data, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;

    if ((uint32)Tester->RxLen + (uint32)Length <= LOOP_RX_SIZE)
    {
        uint16 Index;

        for (Index = 0U; Index < Length; Index++)
        {
            Tester->Rx[(uint16)(Tester->RxHead + Tester->RxLen + Index) % LOOP_RX_SIZE] = Data[Index];
        }
        Tester->RxLen = (uint16)(Tester->RxLen + Length);
        Result = E_OK;
    }
    return Result;
}

/**
 * @brief Find a free engine socket.
 * @return Index of the socket, TCPIP_ENGINE_INVALID_HANDLE when none is free.
 */
static TcpIp_EngineHandleType Loop_Alloc(void)
{
    TcpIp_EngineHandleType Index;

    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        if (Loop_Sockets[Index].Used == STD_FALSE)
        {
            Loop_Sockets[Index].Used = STD_TRUE;
            Loop_Sockets[Index].RxHead = 0U;
            Loop_Sockets[Index].RxLen = 0U;
            Loop_Sockets[Index].Peer = LOOP_NO_PEER;
            break;
        }
    }
    return Index;
}

/* ---- Engine interface ---- */

static Std_ReturnType Loop_Init(const TcpIp_ConfigType * ConfigPtr)
{
    TcpIp_EngineHandleType Index;
    uint8 T;

    (void)ConfigPtr;
    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        Loop_Sockets[Index].Used = STD_FALSE;
    }
    for (T = 0U; T < LOOP_MAX_TESTERS; T++)
    {
        Loop_Testers[T].Used = STD_FALSE;
    }
    return E_OK;
}

static Std_ReturnType Loop_IpConfig(uint8 CtrlIdx, const TcpIp_CtrlConfigType * CtrlPtr)
{
    (void)CtrlIdx;
    (void)CtrlPtr;
    return E_OK;
}

static TcpIp_EngineHandleType Loop_Socket(TcpIp_SocketDomainType Domain, TcpIp_ProtocolType Protocol)
{
    TcpIp_EngineHandleType Handle = Loop_Alloc();

    if (Handle != TCPIP_ENGINE_INVALID_HANDLE)
    {
        Loop_Sockets[Handle].State = LOOP_BOUND;
        Loop_Sockets[Handle].Domain = Domain;
        Loop_Sockets[Handle].Protocol = Protocol;
        Loop_Sockets[Handle].Port = LOOP_PORT_ANY;
        Loop_Sockets[Handle].MaxConnections = 0U;
        Loop_Sockets[Handle].RemotePort = 0U;
    }
    return Handle;
}

static Std_ReturnType Loop_Bind(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * LocalPtr)
{
    Std_ReturnType Result = E_OK;
    TcpIp_EngineHandleType Index;

    /* The port must be free among sockets of the same protocol. */
    for (Index = 0U; (Index < LOOP_MAX_SOCKETS) && (Result == E_OK); Index++)
    {
        if ((Index != Handle) && (Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].Port == LocalPtr->Port) &&
            (Loop_Sockets[Index].Protocol == Loop_Sockets[Handle].Protocol) && (LocalPtr->Port != LOOP_PORT_ANY))
        {
            Result = E_NOT_OK;
        }
    }
    if (Result == E_OK)
    {
        Loop_Sockets[Handle].Port = LocalPtr->Port;
    }
    return Result;
}

static Std_ReturnType Loop_Listen(TcpIp_EngineHandleType Handle, uint16 MaxConnections)
{
    Std_ReturnType Result = E_NOT_OK;

    if ((Loop_Sockets[Handle].Protocol == TCPIP_PROT_TCP) && (Loop_Sockets[Handle].Port != LOOP_PORT_ANY))
    {
        Loop_Sockets[Handle].State = LOOP_LISTEN;
        Loop_Sockets[Handle].MaxConnections = MaxConnections;
        Result = E_OK;
    }
    return Result;
}

static Std_ReturnType Loop_Connect(TcpIp_EngineHandleType Handle, const TcpIp_SockAddrInetType * RemotePtr)
{
    Std_ReturnType Result = E_NOT_OK;

    if (Loop_Sockets[Handle].Protocol == TCPIP_PROT_TCP)
    {
        Loop_Sockets[Handle].State = LOOP_CONNECTING;
        Loop_Sockets[Handle].Remote = *RemotePtr;
        Loop_Sockets[Handle].RemotePort = RemotePtr->Port;
        Result = E_OK;
    }
    return Result;
}

static Std_ReturnType Loop_JoinMulticast(TcpIp_EngineHandleType Handle, const uint8 * GroupPtr)
{
    (void)Handle;
    (void)GroupPtr;
    return E_OK;
}

static Std_ReturnType Loop_Send(TcpIp_EngineHandleType Handle, const uint8 * DataPtr, uint16 Length,
                                const TcpIp_SockAddrInetType * RemotePtr)
{
    Std_ReturnType Result = E_NOT_OK;
    Loop_SocketType * Sock = &Loop_Sockets[Handle];

    if (Sock->Protocol == TCPIP_PROT_TCP)
    {
        if ((Sock->State == LOOP_CONNECTED) && (Sock->Peer >= 0))
        {
            Result = Loop_QueueTester(&Loop_Testers[Sock->Peer], DataPtr, Length);
        }
    }
    else
    {
        uint16 Port = (RemotePtr != NULL_PTR) ? RemotePtr->Port : Sock->RemotePort;
        TcpIp_LoopTesterType T;

        for (T = 0; ((uint8)T < LOOP_MAX_TESTERS) && (Result != E_OK); T++)
        {
            if ((Loop_Testers[T].Used == STD_TRUE) && (Loop_Testers[T].Port == Port))
            {
                Result = Loop_QueueTester(&Loop_Testers[T], DataPtr, Length);
            }
        }
    }
    return Result;
}

static Std_ReturnType Loop_Close(TcpIp_EngineHandleType Handle, boolean Abort)
{
    (void)Abort;
    Loop_Sockets[Handle].State = LOOP_CLOSING;
    return E_OK;
}

/**
 * @brief Deliver the pending events of one engine socket.
 * @param[in,out] Sock Socket of the engine.
 * @param[in] Handle Handle of the socket.
 * @param[in] CallbacksPtr Callbacks of TcpIp.
 * @return void
 */
static void Loop_Deliver(Loop_SocketType * Sock, TcpIp_EngineHandleType Handle,
                         const TcpIp_EngineCallbacksType * CallbacksPtr)
{
    if (Sock->State == LOOP_CLOSING)
    {
        Sock->Used = STD_FALSE;
        CallbacksPtr->TcpIp_EngineClosed(Handle);
    }
    else if (Sock->State == LOOP_CONNECTING)
    {
        Sock->State = LOOP_CONNECTED;
        CallbacksPtr->TcpIp_EngineConnected(Handle, &Sock->Remote);
    }
    else if ((Sock->RxLen > 0U) && (Sock->Peer >= 0) &&
             (((Sock->Protocol == TCPIP_PROT_UDP) && (Sock->State == LOOP_BOUND)) ||
              ((Sock->Protocol == TCPIP_PROT_TCP) && (Sock->State == LOOP_CONNECTED))))
    {
        TcpIp_SockAddrInetType Remote;
        uint16 Chunk = (Sock->RxLen > LOOP_RX_CHUNK) ? LOOP_RX_CHUNK : Sock->RxLen;
        uint8 Data[LOOP_RX_CHUNK];
        uint16 Index;

        if (Sock->Protocol == TCPIP_PROT_UDP)
        {
            Remote = Sock->Remote;
        }
        else
        {
            if (Sock->Protocol == TCPIP_PROT_UDP)
        {
            Remote = Sock->Remote;
        }
        else
        {
            Loop_TesterAddrOf((TcpIp_LoopTesterType)Sock->Peer, &Remote);
        }
        }
        for (Index = 0U; Index < Chunk; Index++)
        {
            Data[Index] = Sock->Rx[(uint16)(Sock->RxHead + Index) % LOOP_RX_SIZE];
        }
        Sock->RxHead = (uint16)((Sock->RxHead + Chunk) % LOOP_RX_SIZE);
        Sock->RxLen = (uint16)(Sock->RxLen - Chunk);
        CallbacksPtr->TcpIp_EngineRxIndication(Handle, &Remote, Data, Chunk);
    }
}

/**
 * @brief Deliver a pending acceptance to the listening socket.
 * @param[in] Listener Handle of the listening socket.
 * @param[in] CallbacksPtr Callbacks of TcpIp.
 * @return void
 */
static void Loop_DeliverAccept(TcpIp_EngineHandleType Listener, const TcpIp_EngineCallbacksType * CallbacksPtr)
{
    TcpIp_EngineHandleType Index;

    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].State == LOOP_CONNECTED) &&
            (Loop_Sockets[Index].Peer >= 0) && (Loop_Sockets[Index].RemotePort == (uint16)Listener))
        {
            TcpIp_SockAddrInetType Remote;

            Loop_TesterAddrOf((TcpIp_LoopTesterType)Loop_Sockets[Index].Peer, &Remote);
            Loop_Sockets[Index].Remote = Remote;
            Loop_Sockets[Index].RemotePort = Remote.Port; /* The listener index is no longer needed. */
            CallbacksPtr->TcpIp_EngineAccepted(Listener, Index, &Remote);
        }
    }
}

static void Loop_MainFunction(uint8 CtrlIdx, const TcpIp_EngineCallbacksType * CallbacksPtr)
{
    TcpIp_EngineHandleType Index;

    (void)CtrlIdx;
    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].State == LOOP_LISTEN))
        {
            Loop_DeliverAccept(Index, CallbacksPtr);
        }
    }
    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        if (Loop_Sockets[Index].Used == STD_TRUE)
        {
            Loop_Deliver(&Loop_Sockets[Index], Index, CallbacksPtr);
        }
    }
}
const TcpIp_EngineType TcpIp_LoopbackEngine =
{
    &Loop_Init,
    &Loop_IpConfig,
    &Loop_Socket,
    &Loop_Bind,
    &Loop_Listen,
    &Loop_Connect,
    &Loop_JoinMulticast,
    &Loop_Send,
    &Loop_Close,
    &Loop_MainFunction
};

/* ---- Tester ---- */

TcpIp_LoopTesterType TcpIp_Loop_TesterConnect(uint16 Port)
{
    TcpIp_LoopTesterType Result = -1;
    TcpIp_EngineHandleType Listener = TCPIP_ENGINE_INVALID_HANDLE;
    TcpIp_EngineHandleType Index;
    uint16 Accepted = 0U;

    for (Index = 0U; Index < LOOP_MAX_SOCKETS; Index++)
    {
        if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].State == LOOP_LISTEN) && (Loop_Sockets[Index].Port == Port))
        {
            Listener = Index;
        }
        else if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].State == LOOP_CONNECTED) &&
                 (Loop_Sockets[Index].Peer >= 0) && (Loop_Sockets[Index].Port == Port))
        {
            Accepted++;
        }
    }
    if ((Listener != TCPIP_ENGINE_INVALID_HANDLE) && (Accepted < Loop_Sockets[Listener].MaxConnections))
    {
        TcpIp_EngineHandleType New;
        uint8 T;

        for (T = 0U; (T < LOOP_MAX_TESTERS) && (Result < 0); T++)
        {
            if (Loop_Testers[T].Used == STD_FALSE)
            {
                Loop_Testers[T].Used = STD_TRUE;
                Loop_Testers[T].Port = (uint16)(0xF000U + T);
                Loop_Testers[T].RxHead = 0U;
                Loop_Testers[T].RxLen = 0U;
                Result = (TcpIp_LoopTesterType)T;
            }
        }
        New = (Result >= 0) ? Loop_Alloc() : TCPIP_ENGINE_INVALID_HANDLE;
        if (New != TCPIP_ENGINE_INVALID_HANDLE)
        {
            Loop_Sockets[New].State = LOOP_CONNECTED;
            Loop_Sockets[New].Domain = Loop_Sockets[Listener].Domain;
            Loop_Sockets[New].Protocol = TCPIP_PROT_TCP;
            Loop_Sockets[New].Port = Port;
            Loop_Sockets[New].Peer = (sint8)Result;
            Loop_Sockets[New].RemotePort = (uint16)Listener; /* Listener index until the event is delivered. */
            Loop_Testers[Result].Socket = New;
        }
        else if (Result >= 0)
        {
            Loop_Testers[Result].Used = STD_FALSE;
            Result = -1;
        }
    }
    return Result;
}
TcpIp_LoopTesterType TcpIp_Loop_TesterAccept(uint16 Port)
{
    TcpIp_LoopTesterType Result = -1;
    TcpIp_EngineHandleType Index;

    for (Index = 0U; (Index < LOOP_MAX_SOCKETS) && (Result < 0); Index++)
    {
        if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].Protocol == TCPIP_PROT_TCP) &&
            ((Loop_Sockets[Index].State == LOOP_CONNECTING) || (Loop_Sockets[Index].State == LOOP_CONNECTED)) &&
            (Loop_Sockets[Index].Peer < 0) && (Loop_Sockets[Index].RemotePort == Port))
        {
            uint8 T;

            for (T = 0U; (T < LOOP_MAX_TESTERS) && (Result < 0); T++)
            {
                if (Loop_Testers[T].Used == STD_FALSE)
                {
                    Loop_Testers[T].Used = STD_TRUE;
                    Loop_Testers[T].Port = Port;
                    Loop_Testers[T].Socket = Index;
                    Loop_Testers[T].RxHead = 0U;
                    Loop_Testers[T].RxLen = 0U;
                    Loop_Sockets[Index].Peer = (sint8)T;
                    Result = (TcpIp_LoopTesterType)T;
                }
            }
        }
    }
    return Result;
}

TcpIp_LoopTesterType TcpIp_Loop_TesterUdp(uint16 Port)
{
    TcpIp_LoopTesterType Result = -1;
    uint8 T;

    for (T = 0U; (T < LOOP_MAX_TESTERS) && (Result < 0); T++)
    {
        if (Loop_Testers[T].Used == STD_FALSE)
        {
            Loop_Testers[T].Used = STD_TRUE;
            Loop_Testers[T].Port = Port;
            Loop_Testers[T].Socket = TCPIP_ENGINE_INVALID_HANDLE;
            Loop_Testers[T].RxHead = 0U;
            Loop_Testers[T].RxLen = 0U;
            Result = (TcpIp_LoopTesterType)T;
        }
    }
    return Result;
}

Std_ReturnType TcpIp_Loop_TesterSend(TcpIp_LoopTesterType Tester, const uint8 * DataPtr, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;

    if ((Tester >= 0) && ((uint8)Tester < LOOP_MAX_TESTERS) && (Loop_Testers[Tester].Used == STD_TRUE))
    {
        uint8 Socket = Loop_Testers[Tester].Socket;

        if (Socket < LOOP_MAX_SOCKETS)
        {
            Result = Loop_Queue(&Loop_Sockets[Socket], DataPtr, Length);
        }
    }
    return Result;
}

Std_ReturnType TcpIp_Loop_TesterSendTo(uint16 Port, const uint8 * DataPtr, uint16 Length)
{
    Std_ReturnType Result = E_NOT_OK;
    TcpIp_EngineHandleType Index;

    for (Index = 0U; (Index < LOOP_MAX_SOCKETS) && (Result != E_OK); Index++)
    {
        if ((Loop_Sockets[Index].Used == STD_TRUE) && (Loop_Sockets[Index].Protocol == TCPIP_PROT_UDP) &&
            (Loop_Sockets[Index].Port == Port))
        {
            uint8 T;

            /* The sender is the tester on the port of the ECU socket; answers go there. */
            Loop_Sockets[Index].Remote.Domain = TCPIP_AF_INET;
            Loop_Sockets[Index].Remote.Port = Port;
            Loop_Sockets[Index].Remote.Addr[0] = Loop_TesterAddr[0];
            Loop_Sockets[Index].Remote.Addr[1] = Loop_TesterAddr[1];
            Loop_Sockets[Index].Remote.Addr[2] = Loop_TesterAddr[2];
            Loop_Sockets[Index].Remote.Addr[3] = Loop_TesterAddr[3];
            Loop_Sockets[Index].Peer = 0;
            Result = Loop_Queue(&Loop_Sockets[Index], DataPtr, Length);
            for (T = 0U; T < LOOP_MAX_TESTERS; T++)
            {
                if ((Loop_Testers[T].Used == STD_TRUE) && (Loop_Testers[T].Port == Port))
                {
                    Loop_Sockets[Index].Peer = (sint8)T;
                }
            }
        }
    }
    return Result;
}

uint16 TcpIp_Loop_TesterReceive(TcpIp_LoopTesterType Tester, uint8 * DataPtr, uint16 Size)
{
    uint16 Count = 0U;

    if ((Tester >= 0) && ((uint8)Tester < LOOP_MAX_TESTERS) && (Loop_Testers[Tester].Used == STD_TRUE) && (DataPtr != NULL_PTR))
    {
        Loop_TesterType * T = &Loop_Testers[Tester];

        uint16 Index;

        Count = (T->RxLen < Size) ? T->RxLen : Size;
        for (Index = 0U; Index < Count; Index++)
        {
            DataPtr[Index] = T->Rx[(uint16)(T->RxHead + Index) % LOOP_RX_SIZE];
        }
        T->RxHead = (uint16)((T->RxHead + Count) % LOOP_RX_SIZE);
        T->RxLen = (uint16)(T->RxLen - Count);
    }
    return Count;
}

void TcpIp_Loop_TesterClose(TcpIp_LoopTesterType Tester)
{
    if ((Tester >= 0) && ((uint8)Tester < LOOP_MAX_TESTERS) && (Loop_Testers[Tester].Used == STD_TRUE))
    {
        uint8 Socket = Loop_Testers[Tester].Socket;

        if (Socket < LOOP_MAX_SOCKETS)
        {
            Loop_Sockets[Socket].Peer = LOOP_NO_PEER;
            if ((Loop_Sockets[Socket].State == LOOP_CONNECTED) || (Loop_Sockets[Socket].State == LOOP_CONNECTING))
            {
                Loop_Sockets[Socket].State = LOOP_CLOSING;
            }
        }
        Loop_Testers[Tester].Used = STD_FALSE;
    }
}
