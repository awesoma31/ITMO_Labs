// Этап 2. Структура (BDD): аппаратные блоки СнК,
// распределение функций по блокам и удовлетворение требований.

package Stage2_Structure {
    private import ScalarValues::*;
    private import Stage1_Requirements::*;

    // ---------- Внешние интерфейсы (порты) ----------
    port def MipiPort  { in item raw : RawImage; }   // от видеосенсора
    port def I2cPort;                                // управление сенсором
    port def DdrPort;                                // LPDDR4
    port def QspiPort;                               // QSPI Flash
    port def RgmiiPort;                              // Ethernet PHY
    port def SdPort;                                 // microSD
    port def GpioPort;                               // реле тревоги

    // ---------- Процессорная подсистема ----------
    part def CpuCluster {
        doc /* Процессорный кластер: 4 x ARM Cortex-A55, 1.6 ГГц, L2 512 КБ */
        attribute cores : Integer = 4;
        attribute freqGHz : Real = 1.6;
        attribute l2KB : Integer = 512;
    }
    part def InterruptController { doc /* Контроллер прерываний (GIC) и таймеры */ }
    part def CpuSubsystem {
        part cpu : CpuCluster;
        part gic : InterruptController;
    }

    // ---------- Видеоподсистема ----------
    part def CsiReceiver {
        doc /* Приёмник MIPI CSI-2: 4 линии x 1.5 Гбит/с */
        attribute lanes : Integer = 4;
        port mipi : MipiPort;
    }
    part def ISP {
        doc /* Процессор обработки изображения: 120 Мпикс/с, WDR 120 дБ */
        attribute mpixPerSec : Real = 120.0;
    }
    part def Accel2D { doc /* 2D-ускоритель: наложение рамок и ID */ }
    part def VPU {
        doc /* Видеокодер H.265/H.264, 2 потока */
        attribute streams : Integer = 2;
    }
    part def VideoSubsystem {
        part csi : CsiReceiver;
        part isp : ISP;
        part g2d : Accel2D;
        part vpu : VPU;
    }

    // ---------- Подсистема ИИ ----------
    part def NPU {
        doc /* Нейроускоритель 2 TOPS INT8 */
        attribute tops : Real = 2.0;
    }
    part def NpuSram { doc /* SRAM NPU 1 МБ: веса и промежуточные карты признаков */ }
    part def AiSubsystem {
        part npu : NPU;
        part sram : NpuSram;
    }

    // ---------- Подсистема памяти ----------
    part def DdrController {
        doc /* Контроллер LPDDR4 32 бит, 6.4 ГБ/с */
        attribute bandwidthGBps : Real = 6.4;
        port lpddr4 : DdrPort;
    }
    part def QspiController { doc /* Контроллер QSPI Flash: прошивка, ОС, веса НС */ port qspiBus : QspiPort; }
    part def OnChipSram     { doc /* Внутренняя SRAM 256 КБ */ }
    part def BootRom        { doc /* Boot ROM 64 КБ: первичный загрузчик */ }
    part def MemorySubsystem {
        part ddrc : DdrController;
        part qspi : QspiController;
        part sram : OnChipSram;
        part rom  : BootRom;
    }

    // ---------- Подсистема интерфейсов ----------
    part def EthernetController { doc /* Контроллер Ethernet: MAC 1 Гбит/с, RGMII */ port rgmii : RgmiiPort; }
    part def SdController       { doc /* Контроллер SD / eMMC */ port sdBus : SdPort; }
    part def I2cController      { doc /* Контроллер I2C: управление сенсором */ port i2cBus : I2cPort; }
    part def GpioController     { doc /* Контроллер GPIO: реле тревоги */ port pins : GpioPort; }
    part def UartController     { doc /* Контроллер UART: отладочная консоль */ }
    part def IoSubsystem {
        part eth  : EthernetController;
        part sdc  : SdController;
        part i2c  : I2cController;
        part gpio : GpioController;
        part uart : UartController;
    }

    // ---------- Системная подсистема ----------
    part def NoC            { doc /* Интерконнект AXI4 (сеть на кристалле) */ }
    part def PMU            { doc /* Управление питанием: DVFS, отключение доменов */ }
    part def SecurityEngine { doc /* AES-256, SHA-256, TRNG, OTP-ключи */ }
    part def ClockUnit      { doc /* Блок тактирования (PLL) */ }
    part def SystemSubsystem {
        part noc : NoC;
        part pmu : PMU;
        part sec : SecurityEngine;
        part clk : ClockUnit;
    }

    // ---------- СнК ----------
    part def SoC :> VideoSurveillanceSoC {
        doc /* Техпроцесс 12 нм, питание 0.8 / 1.8 / 3.3 В */
        part cpuSub   : CpuSubsystem;
        part videoSub : VideoSubsystem;
        part aiSub    : AiSubsystem;
        part memSub   : MemorySubsystem;
        part ioSub    : IoSubsystem;
        part sysSub   : SystemSubsystem;

        // все блоки обмениваются данными через NoC
        connect sysSub.noc to cpuSub.cpu;
        connect sysSub.noc to videoSub.csi;
        connect sysSub.noc to videoSub.isp;
        connect sysSub.noc to videoSub.g2d;
        connect sysSub.noc to videoSub.vpu;
        connect sysSub.noc to aiSub.npu;
        connect sysSub.noc to memSub.ddrc;
        connect sysSub.noc to memSub.qspi;
        connect sysSub.noc to ioSub.eth;
        connect sysSub.noc to ioSub.sdc;
        connect sysSub.noc to sysSub.sec;

        // ---------- IBD: внешние порты кристалла ----------
        port mipi    : MipiPort;
        port i2c     : I2cPort;
        port lpddr4  : DdrPort;
        port qspi    : QspiPort;
        port rgmii   : RgmiiPort;
        port sd      : SdPort;
        port gpio    : GpioPort;

        bind mipi   = videoSub.csi.mipi;
        bind i2c    = ioSub.i2c.i2cBus;
        bind lpddr4 = memSub.ddrc.lpddr4;
        bind qspi   = memSub.qspi.qspiBus;
        bind rgmii  = ioSub.eth.rgmii;
        bind sd     = ioSub.sdc.sdBus;
        bind gpio   = ioSub.gpio.pins;

        // ---------- IBD: потоки данных между модулями (через NoC и DDR) ----------
        flow of RawImage   from videoSub.csi to videoSub.isp;
        flow of YuvImage   from videoSub.isp to aiSub.npu;
        flow of Persons    from aiSub.npu    to cpuSub.cpu;
        flow of Tracks     from cpuSub.cpu   to videoSub.g2d;
        flow of YuvImage   from videoSub.g2d to videoSub.vpu;
        flow of H265Stream from videoSub.vpu to ioSub.eth;
        flow of H265Stream from videoSub.vpu to ioSub.sdc;
        flow of AlarmEvent from cpuSub.cpu   to ioSub.eth;
        flow of AlarmEvent from cpuSub.cpu   to ioSub.gpio;
        flow of Settings   from ioSub.eth    to cpuSub.cpu;
        flow of Firmware   from memSub.qspi  to sysSub.sec;
    }

    part soc : SoC;

    // ---------- Распределение функций по блокам ----------
    action functions {
        action receive   : ReceiveVideo;
        action process   : ProcessImage;
        action detect    : DetectPeople;
        action track     : TrackPeople;
        action zones     : AnalyzeZones;
        action overlay   : DrawOverlay;
        action encode    : EncodeVideo;
        action transmit  : StreamVideo;
        action notify    : NotifyAlarm;
        action recordIt  : RecordClip;
        action setup     : ApplySettings;
        action update    : UpdateFirmware;
        action boot      : SecureBoot;
    }

    allocate functions.receive  to soc.videoSub.csi;
    allocate functions.process  to soc.videoSub.isp;
    allocate functions.detect   to soc.aiSub.npu;
    allocate functions.track    to soc.cpuSub.cpu;
    allocate functions.zones    to soc.cpuSub.cpu;
    allocate functions.overlay  to soc.videoSub.g2d;
    allocate functions.encode   to soc.videoSub.vpu;
    allocate functions.transmit to soc.ioSub.eth;
    allocate functions.notify   to soc.ioSub.eth;
    allocate functions.recordIt to soc.ioSub.sdc;
    allocate functions.setup    to soc.cpuSub.cpu;
    allocate functions.update   to soc.memSub.qspi;
    allocate functions.boot     to soc.sysSub.sec;

    // ---------- Удовлетворение требований ----------
    satisfy npuPerf                 by soc;   // NPU
    satisfy ispThrough              by soc;   // ISP
    satisfy memBandwidth            by soc;   // контроллер DDR
    satisfy hwEncoder               by soc;   // VPU
    satisfy hwCrypto                by soc;   // блок безопасности
    satisfy spec.functional.tracking by soc;  // процессорный кластер
    satisfy spec.functional.alarm   by soc;   // контроллер Ethernet
    satisfy spec.physical.power     by soc;   // PMU
}
