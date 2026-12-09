// Copyright (C) 2024 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QtTest/QtTest>
#include "testserverlib.h"
#include <testserver/testserverlib.h>
#include "testserver/testserver.h"
#include "../conversion/comutil_p.h"
#include <QtAxBase/private/qbstr_p.h>
#include <QtCore/private/qcomptr_p.h>
#include <QAxObject>
#include "strictconnectionpoint.h"
#include "propertynotifysource.h"

class tst_qaxobjectcom : public QObject
{
    Q_OBJECT
private slots:
    void comObject_receivesVARIANT_whenCalledWithQVariant_data()
    {
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<ComVariant>("expected");

        QTest::addRow("bool") << QVariant{ true } << ComVariant{ VARIANT_TRUE };
        QTest::addRow("short") << QVariant{ static_cast<short>(3) }
                               << ComVariant{ static_cast<int>(3) }; // TODO: Fixme
        QTest::addRow("unsigned short") << QVariant{ static_cast<ushort>(3) }
                                        << ComVariant{ static_cast<int>(3) }; // TODO: Fixme
        QTest::addRow("int") << QVariant{ 3 } << ComVariant{ 3 };
        QTest::addRow("unsigned int") << QVariant{ 3u } << ComVariant{ 3u };
        QTest::addRow("long long") << QVariant{ 3ll } << ComVariant{ 3ll };
        QTest::addRow("unsigned long long") << QVariant{ 3ull } << ComVariant{ 3ull };
        QTest::addRow("float") << QVariant{ 3.3f } << ComVariant{ 3.3f };
        QTest::addRow("double") << QVariant{ 3.3 } << ComVariant{ 3.3 };
    }

    void comObject_receivesVARIANT_whenCalledWithQVariant()
    {
        QFETCH(const QVariant, value);
        QFETCH(const ComVariant, expected);

        // Arrange
        ComServerLib::TestServer server;
        const ComPtr<Receiver> observer = makeComObject<Receiver>();
        server.SetObserver(observer.Get());

        // Act
        server.VariantIn(value);

        // Assert
        QCOMPARE_EQ(observer->lastArg, expected);
    }

    void comObject_receivesVariantContainingBSTRArray_whenCalledWithQVariantStringList()
    {
        // Arrange
        ComServerLib::TestServer server;
        const ComPtr<Receiver> observer = makeComObject<Receiver>();
        server.SetObserver(observer.Get());

        const QVariant value{ QList{ QVariant{ "A" }, QVariant{ "BC" } } };

        // Act
        server.VariantIn(value);

        // Assert
        QVERIFY(V_ISARRAY(&observer->lastArg));

        const SafeArray safeArray{ V_ARRAY(&observer->lastArg) };

        const QSpan<ComVariant> items = *safeArray.data<ComVariant>();

        QCOMPARE_EQ(items[0], ComVariant{ QBStr{ L"A" } });
        QCOMPARE_EQ(items[1], ComVariant{ QBStr{ L"BC" } });
    }

    void comObject_receivesEnum_whenCalledWithGeneratedEnumType()
    {
        // Arrange
        ComServerLib::TestServer server;
        const ComPtr<Receiver> observer = makeComObject<Receiver>();
        server.SetObserver(observer.Get());

        // Act
        // dumpcpp qualifies enum parameter types with the type library's
        // namespace (e.g. "ComServerLib::TestEnum"), while the enumerator
        // itself is registered in the meta object under its unqualified
        // name. Fetch the value through the generated getter instead of
        // spelling out the generated enum type, then pass it back in so
        // this only depends on the method names, not on dumpcpp's naming.
        const auto value = server.GetTestEnumValue();
        server.EnumIn(value);

        // Assert
        QCOMPARE_EQ(observer->lastEnum, TestEnumSecond);
    }

    void comObject_receivesVariantContainingUnsignedCharArray_whenCalledWithQVariantByteArray()
    {
        // Arrange
        ComServerLib::TestServer server;
        const ComPtr<Receiver> observer = makeComObject<Receiver>();
        server.SetObserver(observer.Get());

        QByteArray byteArray{ "Hello world" };
        const QVariant value = QVariant::fromValue(byteArray);

        // Act
        server.VariantIn(value);

        // Assert
        QVERIFY(V_ISARRAY(&observer->lastArg));

        const SafeArray receivedArg{ V_ARRAY(&observer->lastArg) };

        QByteArray data = QByteArray(*receivedArg.data<unsigned char>());

        QCOMPARE_EQ(byteArray, data);
    }

    void comObject_advisesEventSink_whenSinkAnswersSourceInterfaceIid()
    {
        // Arrange
        const ComPtr<StrictEventSource> source = makeComObject<StrictEventSource>();

        // Act
        const QAxObject control{ static_cast<IDispatch *>(source.Get()) };
        // The container connects event sinks while generating the meta object,
        // which happens on first use.
        control.metaObject();

        // Assert
        QVERIFY(source->adviseCalled());
        QCOMPARE_EQ(source->adviseResult(), S_OK);
    }

    void propertyChanged_isEmitted_whenSourceNotifiesThroughPropertyNotifySink()
    {
        // Arrange
        // The sink's connection point IID is IID_IPropertyNotifySink, so
        // QueryInterface() must hand out a genuine IPropertyNotifySink and
        // not the IDispatch used for source dispinterfaces.
        const ComPtr<PropertyNotifySource> source = makeComObject<PropertyNotifySource>();
        QAxObject control{ static_cast<IDispatch *>(source.Get()) };
        // The container connects event sinks while generating the meta object,
        // which happens on first use.
        control.metaObject();

        QVERIFY(source->adviseCalled());
        QCOMPARE_EQ(source->adviseResult(), S_OK);

        QSignalSpy spy{ &control, &QAxObject::propertyChanged };

        // Act
        const HRESULT hr = source->notifyChanged(kBindableValueDispId);

        // Assert
        QCOMPARE_EQ(hr, S_OK);
        QCOMPARE_EQ(spy.size(), 1);
        QCOMPARE_EQ(spy.first().first().toString(), QStringLiteral("value"));
    }

    void typedChangedSignal_isEmitted_whenSourceNotifiesThroughPropertyNotifySink()
    {
        // Arrange
        const ComPtr<PropertyNotifySource> source = makeComObject<PropertyNotifySource>();
        QAxObject control{ static_cast<IDispatch *>(source.Get()) };
        control.metaObject();

        QCOMPARE_EQ(source->adviseCount(), 1);

        QSignalSpy spy{ &control, SIGNAL(valueChanged(int)) };
        QVERIFY(spy.isValid());

        // Act
        const HRESULT hr = source->notifyChanged(kBindableValueDispId);

        // Assert
        QCOMPARE_EQ(hr, S_OK);
        QCOMPARE_EQ(spy.size(), 1);
        QCOMPARE_EQ(spy.first().first().toInt(), kBindableValue);
    }

    void changedSignals_areEmittedForEachBindableProperty_whenSourceNotifies()
    {
        // Arrange
        // Both properties register their mapping with the same sink. If looking
        // up the sink for the second property returned nothing, it would replace
        // the first one's sink and the first property would lose its signal.
        const ComPtr<PropertyNotifySource> source = makeComObject<PropertyNotifySource>();
        QAxObject control{ static_cast<IDispatch *>(source.Get()) };
        control.metaObject();

        QCOMPARE_EQ(source->adviseCount(), 1);

        QSignalSpy valueSpy{ &control, SIGNAL(valueChanged(int)) };
        QSignalSpy otherSpy{ &control, SIGNAL(OtherChanged(int)) };
        QVERIFY(valueSpy.isValid());
        QVERIFY(otherSpy.isValid());

        // Act
        const HRESULT valueHr = source->notifyChanged(kBindableValueDispId);
        const HRESULT otherHr = source->notifyChanged(kBindableOtherDispId);

        // Assert
        QCOMPARE_EQ(valueHr, S_OK);
        QCOMPARE_EQ(otherHr, S_OK);
        QCOMPARE_EQ(valueSpy.size(), 1);
        QCOMPARE_EQ(valueSpy.first().first().toInt(), kBindableValue);
        QCOMPARE_EQ(otherSpy.size(), 1);
        QCOMPARE_EQ(otherSpy.first().first().toInt(), kBindableOther);
    }
};

QTEST_MAIN(tst_qaxobjectcom)
#include "tst_qaxobjectcom.moc"
