// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#ifndef STRICTCONNECTIONPOINT_H
#define STRICTCONNECTIONPOINT_H

#include <qt_windows.h>
#include <ocidl.h>

#include <QString>
#include <QtCore/private/qcomobject_p.h>
#include <QtCore/private/qcomptr_p.h>

// Source dispinterface IID, as declared for IComServerEvents in testserverlib.idl.
// MIDL does not emit a DIID_ constant for dispinterfaces, so it is spelled out here.
static constexpr IID kComServerEventsIid = {
    0x6b1f3c2e, 0x8d4a, 0x4f7b, { 0x9e, 0x21, 0x3a, 0x5c, 0x7d, 0x9f, 0x0b, 0x14 }
};

// Coclass TestEventSource from testserverlib.idl. Defined here because the
// test executable does not link the CLSID definitions from the generated code.
static constexpr CLSID kTestEventSourceClsid = {
    0x0c7e9a41, 0x2b3d, 0x4e58, { 0xa6, 0xf1, 0xd8, 0x2c, 0x5b, 0x4e, 0x7a, 0x93 }
};

// In-process event source with a strict connection point. Like the .NET COM
// interop, Advise() queries the sink for the source dispinterface IID and fails
// if the sink does not answer it. The type info comes from the test server's
// type library, so the container discovers the source interface the same way
// it does for a real COM server.
class StrictEventSource : public QComObject<IDispatch, IProvideClassInfo,
                                            IConnectionPointContainer, IConnectionPoint>
{
public:
    StrictEventSource()
    {
        const QString path = QString::fromUtf8(TESTSERVER_TLB);
        ComPtr<ITypeLib> typeLib;
        LoadTypeLib(reinterpret_cast<const wchar_t *>(path.utf16()), &typeLib);
        if (typeLib)
            typeLib->GetTypeInfoOfGuid(kTestEventSourceClsid, &m_classInfo);
    }

    bool adviseCalled() const { return m_adviseCalled; }
    HRESULT adviseResult() const { return m_adviseResult; }

    // IDispatch
    HRESULT __stdcall GetTypeInfoCount(UINT *) override { return E_NOTIMPL; }
    HRESULT __stdcall GetTypeInfo(UINT, LCID, ITypeInfo **) override { return E_NOTIMPL; }
    HRESULT __stdcall GetIDsOfNames(REFIID, LPOLESTR *, UINT, LCID, DISPID *) override
    { return E_NOTIMPL; }
    HRESULT __stdcall Invoke(DISPID, REFIID, LCID, WORD, DISPPARAMS *, VARIANT *,
                             EXCEPINFO *, UINT *) override
    { return E_NOTIMPL; }

    // IProvideClassInfo
    HRESULT __stdcall GetClassInfo(ITypeInfo **info) override
    {
        if (!info)
            return E_POINTER;
        *info = m_classInfo.Get();
        if (*info)
            (*info)->AddRef();
        return *info ? S_OK : E_FAIL;
    }

    // IConnectionPointContainer
    HRESULT __stdcall EnumConnectionPoints(IEnumConnectionPoints **) override
    { return E_NOTIMPL; }

    HRESULT __stdcall FindConnectionPoint(REFIID riid, IConnectionPoint **point) override
    {
        if (!point)
            return E_POINTER;
        *point = nullptr;
        if (riid != kComServerEventsIid)
            return CONNECT_E_NOCONNECTION;
        *point = this;
        AddRef();
        return S_OK;
    }

    // IConnectionPoint
    HRESULT __stdcall GetConnectionInterface(IID *iid) override
    {
        if (!iid)
            return E_POINTER;
        *iid = kComServerEventsIid;
        return S_OK;
    }

    HRESULT __stdcall GetConnectionPointContainer(IConnectionPointContainer **) override
    { return E_NOTIMPL; }

    HRESULT __stdcall Advise(IUnknown *sink, DWORD *cookie) override
    {
        if (!sink || !cookie)
            return E_POINTER;
        ComPtr<IDispatch> eventDispatch;
        m_adviseResult = sink->QueryInterface(kComServerEventsIid, &eventDispatch);
        m_adviseCalled = true;
        if (FAILED(m_adviseResult))
            return m_adviseResult;
        *cookie = 1;
        return S_OK;
    }

    HRESULT __stdcall Unadvise(DWORD) override { return S_OK; }

    HRESULT __stdcall EnumConnections(IEnumConnections **) override { return E_NOTIMPL; }

private:
    ComPtr<ITypeInfo> m_classInfo;
    bool m_adviseCalled = false;
    HRESULT m_adviseResult = E_FAIL;
};

#endif // STRICTCONNECTIONPOINT_H
