// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#ifndef PROPERTYNOTIFYSOURCE_H
#define PROPERTYNOTIFYSOURCE_H

#include <qt_windows.h>
#include <ocidl.h>

#include <QString>
#include <QtCore/private/qcomobject_p.h>
#include <QtCore/private/qcomptr_p.h>

// Coclass TestBindableSource from testserverlib.idl. Defined here because the
// test executable does not link the CLSID definitions from the generated code.
static constexpr CLSID kTestBindableSourceClsid = {
    0x5d2a8f13, 0x7c64, 0x4b09, { 0x83, 0xe5, 0x1f, 0x9a, 0x6e, 0x30, 0xc7, 0xd2 }
};

// DISPID of the bindable "Value" property of IComServerBindable.
static constexpr DISPID kBindableValueDispId = 10;
// DISPID of the bindable "Other" property of IComServerBindable.
static constexpr DISPID kBindableOtherDispId = 11;

// Values the source reports for the two properties.
static constexpr int kBindableValue = 42;
static constexpr int kBindableOther = 7;

// Minimal IEnumConnectionPoints over a single connection point.
class SingleConnectionPointEnum : public QComObject<IEnumConnectionPoints>
{
public:
    explicit SingleConnectionPointEnum(IConnectionPoint *point) : m_point(point) { }

    HRESULT __stdcall Next(ULONG count, IConnectionPoint **points, ULONG *fetched) override
    {
        ULONG n = 0;
        if (count > 0 && m_position == 0) {
            points[0] = m_point.Get();
            points[0]->AddRef();
            m_position = 1;
            n = 1;
        }
        if (fetched)
            *fetched = n;
        return n == count ? S_OK : S_FALSE;
    }

    HRESULT __stdcall Skip(ULONG count) override
    {
        m_position += count;
        return m_position <= 1 ? S_OK : S_FALSE;
    }

    HRESULT __stdcall Reset() override
    {
        m_position = 0;
        return S_OK;
    }

    HRESULT __stdcall Clone(IEnumConnectionPoints **) override { return E_NOTIMPL; }

private:
    ComPtr<IConnectionPoint> m_point;
    ULONG m_position = 0;
};

// In-process source exposing a bindable property and an IPropertyNotifySink
// connection point. Advise() keeps the interface it obtains from the sink by
// querying for IID_IPropertyNotifySink, so a test can notify through it exactly
// like a real control does. The type info comes from the test server's type
// library, so the container discovers the bindable property the same way it
// does for a real COM server.
class PropertyNotifySource : public QComObject<IDispatch, IProvideClassInfo,
                                               IConnectionPointContainer, IConnectionPoint>
{
public:
    PropertyNotifySource()
    {
        const QString path = QString::fromUtf8(TESTSERVER_TLB);
        ComPtr<ITypeLib> typeLib;
        LoadTypeLib(reinterpret_cast<const wchar_t *>(path.utf16()), &typeLib);
        if (typeLib)
            typeLib->GetTypeInfoOfGuid(kTestBindableSourceClsid, &m_classInfo);
        if (m_classInfo) {
            HREFTYPE ref = 0;
            if (SUCCEEDED(m_classInfo->GetRefTypeOfImplType(0, &ref)))
                m_classInfo->GetRefTypeInfo(ref, &m_dispatchInfo);
        }
    }

    bool adviseCalled() const { return m_adviseCalled; }
    int adviseCount() const { return m_adviseCount; }
    HRESULT adviseResult() const { return m_adviseResult; }

    // Notifies the advised sink that the property changed.
    HRESULT notifyChanged(DISPID dispId)
    {
        return m_sink ? m_sink->OnChanged(dispId) : E_UNEXPECTED;
    }

    // IDispatch
    HRESULT __stdcall GetTypeInfoCount(UINT *count) override
    {
        if (!count)
            return E_POINTER;
        *count = m_dispatchInfo ? 1 : 0;
        return S_OK;
    }
    HRESULT __stdcall GetTypeInfo(UINT index, LCID, ITypeInfo **info) override
    {
        if (!info)
            return E_POINTER;
        *info = nullptr;
        if (index != 0 || !m_dispatchInfo)
            return DISP_E_BADINDEX;
        *info = m_dispatchInfo.Get();
        (*info)->AddRef();
        return S_OK;
    }
    HRESULT __stdcall GetIDsOfNames(REFIID, LPOLESTR *names, UINT count, LCID, DISPID *ids) override
    {
        if (!names || !ids || count != 1)
            return E_INVALIDARG;
        const QString name = QString::fromWCharArray(names[0]);
        if (name.compare(QLatin1String("Value"), Qt::CaseInsensitive) == 0) {
            ids[0] = kBindableValueDispId;
            return S_OK;
        }
        if (name.compare(QLatin1String("Other"), Qt::CaseInsensitive) == 0) {
            ids[0] = kBindableOtherDispId;
            return S_OK;
        }
        ids[0] = DISPID_UNKNOWN;
        return DISP_E_UNKNOWNNAME;
    }
    // Serves the bindable properties so the container can read the new value
    // when it emits the typed <name>Changed(int) signal.
    HRESULT __stdcall Invoke(DISPID dispId, REFIID, LCID, WORD flags, DISPPARAMS *, VARIANT *result,
                             EXCEPINFO *, UINT *) override
    {
        if (!(flags & DISPATCH_PROPERTYGET) || !result)
            return E_NOTIMPL;
        switch (dispId) {
        case kBindableValueDispId:
            V_VT(result) = VT_I4;
            V_I4(result) = kBindableValue;
            return S_OK;
        case kBindableOtherDispId:
            V_VT(result) = VT_I4;
            V_I4(result) = kBindableOther;
            return S_OK;
        default:
            return DISP_E_MEMBERNOTFOUND;
        }
    }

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
    HRESULT __stdcall EnumConnectionPoints(IEnumConnectionPoints **points) override
    {
        if (!points)
            return E_POINTER;
        *points = makeComObject<SingleConnectionPointEnum>(static_cast<IConnectionPoint *>(this))
                          .Detach();
        return S_OK;
    }

    HRESULT __stdcall FindConnectionPoint(REFIID riid, IConnectionPoint **point) override
    {
        if (!point)
            return E_POINTER;
        *point = nullptr;
        if (riid != IID_IPropertyNotifySink)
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
        *iid = IID_IPropertyNotifySink;
        return S_OK;
    }

    HRESULT __stdcall GetConnectionPointContainer(IConnectionPointContainer **) override
    { return E_NOTIMPL; }

    HRESULT __stdcall Advise(IUnknown *sink, DWORD *cookie) override
    {
        if (!sink || !cookie)
            return E_POINTER;
        m_sink.Reset();
        m_adviseResult = sink->QueryInterface(IID_IPropertyNotifySink, &m_sink);
        m_adviseCalled = true;
        ++m_adviseCount;
        if (FAILED(m_adviseResult))
            return m_adviseResult;
        *cookie = 1;
        return S_OK;
    }

    HRESULT __stdcall Unadvise(DWORD) override
    {
        m_sink.Reset();
        return S_OK;
    }

    HRESULT __stdcall EnumConnections(IEnumConnections **) override { return E_NOTIMPL; }

private:
    ComPtr<ITypeInfo> m_classInfo;
    ComPtr<ITypeInfo> m_dispatchInfo;
    ComPtr<IPropertyNotifySink> m_sink;
    bool m_adviseCalled = false;
    int m_adviseCount = 0;
    HRESULT m_adviseResult = E_FAIL;
};

#endif // PROPERTYNOTIFYSOURCE_H
