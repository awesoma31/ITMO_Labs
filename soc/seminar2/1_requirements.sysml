package Stage1_Requirements {
    public import Context::*;
    public import Functions::*;
    public import UseCases::*;
    public import Requirements::*;

    // ---------- Субъект и акторы ----------
    package Context {
        private import ScalarValues::*;
        private import ISQ::*;

        part def VideoSurveillanceSoC {
            doc /* Однокристальная система камеры видеонаблюдения */
            attribute frameRate : Real;          // кадр/с
            attribute resolutionMpix : Real;     // Мп
            attribute detectionFps : Real;       // кадр/с детекции
            attribute detectionMap : Real;       // 0..1
            attribute maxTracks : Integer;
            attribute alarmLatency : DurationValue;
            attribute videoLatency : DurationValue;
            attribute power : PowerValue;
            attribute npuTops : Real;
            attribute ispMpixPerSec : Real;
            attribute ddrBandwidthGBps : Real;
        }

        part def VideoSensor { doc /* CMOS-видеосенсор 4 Мп (MIPI CSI-2) */ }
        part def Operator    { doc /* Оператор поста охраны */ }
        part def VmsServer   { doc /* Видеосервер (Video Management System) */ }
        part def Installer   { doc /* Инсталлятор / администратор */ }
    }

    // ---------- Функции ----------
    package Functions {
        item def RawImage;
        item def YuvImage;
        item def Persons;
        item def Tracks;
        item def H265Stream;
        item def AlarmEvent;
        item def Settings;
        item def Firmware;

        action def ReceiveVideo  { out raw : RawImage; }
        action def ProcessImage  { in raw : RawImage;    out img : YuvImage; }
        action def DetectPeople  { in img : YuvImage;    out persons : Persons; }
        action def TrackPeople   { in persons : Persons; out tracks : Tracks; }
        action def AnalyzeZones  { in tracks : Tracks;   out alarm : AlarmEvent; }
        action def DrawOverlay   { in img : YuvImage; in tracks : Tracks; out composed : YuvImage; }
        action def EncodeVideo   { in img : YuvImage;    out video : H265Stream; }
        action def StreamVideo   { in video : H265Stream; }
        action def NotifyAlarm   { in alarm : AlarmEvent; }
        action def RecordClip    { in video : H265Stream; }
        action def ApplySettings { in settings : Settings; }
        action def UpdateFirmware { in fw : Firmware; }
        action def SecureBoot;
    }

    // ---------- Варианты использования ----------
    package UseCases {
        private import Context::*;
        private import Stage2_Structure::*;   // модули СнК выступают акторами

        use case def Surveillance {
            doc /* Видеонаблюдение (основной сценарий) */
            subject soc : VideoSurveillanceSoC;
        }
        use case def ReceiveVideoUC {
            doc /* Приём видео с сенсора — приёмник MIPI CSI-2 */
            subject soc : VideoSurveillanceSoC; actor csi : CsiReceiver;
            actor sensor : VideoSensor;
        }
        use case def ProcessImageUC   { doc /* Обработка изображения — ISP */ subject soc : VideoSurveillanceSoC; actor isp : ISP; }
        use case def RecognizePeople  { doc /* Распознавание людей — NPU */ subject soc : VideoSurveillanceSoC; actor npu : NPU; }
        use case def TrackPeopleUC    { doc /* Трекинг людей — процессорный кластер */ subject soc : VideoSurveillanceSoC; actor cpu : CpuCluster; }
        use case def AnalyzeZonesUC   { doc /* Анализ зон и линий — процессорный кластер */ subject soc : VideoSurveillanceSoC; actor cpu : CpuCluster; }
        use case def DrawOverlayUC    { doc /* Наложение рамок и ID — 2D-ускоритель */ subject soc : VideoSurveillanceSoC; actor g2d : Accel2D; }
        use case def EncodeVideoUC    { doc /* Кодирование видео — VPU */ subject soc : VideoSurveillanceSoC; actor vpu : VPU; }
        use case def StreamVideoUC {
            doc /* Трансляция видео — контроллер Ethernet */
            subject soc : VideoSurveillanceSoC; actor eth : EthernetController;
            actor operator : Operator;
            actor vms : VmsServer;
        }
        use case def NotifyAlarmUC {
            doc /* Оповещение о тревоге — контроллер Ethernet, GPIO */
            subject soc : VideoSurveillanceSoC; actor eth : EthernetController; actor gpio : GpioController;
            actor operator : Operator;
            actor vms : VmsServer;
        }
        use case def RecordClipUC {
            doc /* Запись фрагмента в архив — контроллер SD */
            subject soc : VideoSurveillanceSoC; actor sdc : SdController;
            actor vms : VmsServer;
        }
        use case def ConfigureCamera {
            doc /* Настройка камеры — процессорный кластер */
            subject soc : VideoSurveillanceSoC; actor cpu : CpuCluster;
            actor installer : Installer;
        }
        use case def UpdateFirmwareUC {
            doc /* Обновление прошивки — блок безопасности, QSPI */
            subject soc : VideoSurveillanceSoC; actor qspi : QspiController; actor sec : SecurityEngine;
            actor installer : Installer;
        }
        use case def SecureBootUC { doc /* Защищённая загрузка — Boot ROM, блок безопасности */ subject soc : VideoSurveillanceSoC; actor sec : SecurityEngine; }

        use case surveillance : Surveillance {
            include use case receiveVideo : ReceiveVideoUC;
            include use case processImage : ProcessImageUC;
            include use case recognize : RecognizePeople {
                include use case trackPeople : TrackPeopleUC {
                    include use case analyzeZones : AnalyzeZonesUC;
                }
            }
            include use case encodeVideo : EncodeVideoUC;
            include use case streamVideo : StreamVideoUC;
        }
        use case drawOverlay : DrawOverlayUC;     // «extend» кодирования
        use case notifyAlarm : NotifyAlarmUC;     // «extend» анализа зон
        use case recordClip : RecordClipUC;       // «extend» тревоги
        use case configure : ConfigureCamera;
        use case updateFw : UpdateFirmwareUC {
            include use case secureBoot : SecureBootUC;
        }
    }

    // ---------- Требования ----------
    package Requirements {
        private import SI::*;
        private import Context::*;

        requirement def <'R0'> SoCSpec {
            doc /* Однокристальная система камеры: распознавание и трекинг людей в реальном времени */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'RF'> FunctionalGroup  { subject soc : VideoSurveillanceSoC; }
        requirement def <'RP'> PerformanceGroup { subject soc : VideoSurveillanceSoC; }
        requirement def <'RN'> PhysicalGroup    { subject soc : VideoSurveillanceSoC; }

        // --- функциональные ---
        requirement def <'F1'> VideoInputReq {
            doc /* MIPI CSI-2, 4 линии, 4 Мп (2688x1520) @ 30 кадр/с */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.resolutionMpix >= 4.0 and soc.frameRate >= 30.0 }
        }
        requirement def <'F2'> ImageProcessingReq {
            doc /* debayer, 3D-шумоподавление, WDR 120 дБ */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'F3'> DetectionReq {
            doc /* Распознавание людей: точность >= 90 % (mAP), дистанция до 30 м */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.detectionMap >= 0.9 }
        }
        requirement def <'F4'> TrackingReq {
            doc /* До 32 человек, ID сохраняется при перекрытии до 2 с */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.maxTracks >= 32 }
        }
        requirement def <'F5'> ZonesReq {
            doc /* До 8 зон и 4 линий пересечения */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'F6'> EncodingReq {
            doc /* H.265/H.264: основной поток 4 Мп@30 + доп. 720p@30 */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'F7'> AlarmReq {
            doc /* Событие ONVIF/MQTT + выход GPIO на реле */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'F8'> ArchiveReq {
            doc /* microSD до 256 ГБ, предзапись 5 с */
            subject soc : VideoSurveillanceSoC;
        }

        // --- производительность ---
        requirement def <'P1'> DetectionRateReq {
            doc /* Детекция >= 15 кадр/с на 4 Мп */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.detectionFps >= 15.0 }
        }
        requirement def <'P2'> AlarmLatencyReq {
            doc /* Задержка кадр -> событие тревоги <= 200 мс */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.alarmLatency <= 0.2 [s] }
        }
        requirement def <'P3'> VideoLatencyReq {
            doc /* Задержка видеопотока <= 150 мс */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.videoLatency <= 0.15 [s] }
        }

        // --- физические и безопасность ---
        requirement def <'N1'> PowerReq {
            doc /* Потребление СнК <= 3 Вт (питание камеры PoE 802.3af) */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.power <= 3 [W] }
        }
        requirement def <'N2'> TemperatureReq {
            doc /* Рабочая температура -40 ... +85 °C */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'N3'> SecurityReq {
            doc /* Защищённая загрузка, AES-256, TLS 1.3 */
            subject soc : VideoSurveillanceSoC;
        }

        // --- производные ---
        requirement def <'D1'> NpuPerfReq {
            doc /* Производительность NPU >= 2 TOPS INT8 */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.npuTops >= 2.0 }
        }
        requirement def <'D2'> IspThroughputReq {
            doc /* Пропускная способность ISP >= 120 Мпикс/с */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.ispMpixPerSec >= 120.0 }
        }
        requirement def <'D3'> MemoryBandwidthReq {
            doc /* LPDDR4, пропускная способность >= 6,4 ГБ/с */
            subject soc : VideoSurveillanceSoC;
            require constraint { soc.ddrBandwidthGBps >= 6.4 }
        }
        requirement def <'D4'> HwEncoderReq {
            doc /* Аппаратный видеокодер */
            subject soc : VideoSurveillanceSoC;
        }
        requirement def <'D5'> HwCryptoReq {
            doc /* Аппаратная криптография */
            subject soc : VideoSurveillanceSoC;
        }

        // ---------- Иерархия ----------
        requirement spec : SoCSpec {
            requirement functional : FunctionalGroup {
                requirement videoInput : VideoInputReq;
                requirement imageProc  : ImageProcessingReq;
                requirement detection  : DetectionReq;
                requirement tracking   : TrackingReq;
                requirement zones      : ZonesReq;
                requirement encoding   : EncodingReq;
                requirement alarm      : AlarmReq;
                requirement archive    : ArchiveReq;
            }
            requirement performance : PerformanceGroup {
                requirement detectionRate : DetectionRateReq;
                requirement alarmLatency  : AlarmLatencyReq;
                requirement videoLatency  : VideoLatencyReq;
            }
            requirement physical : PhysicalGroup {
                requirement power       : PowerReq;
                requirement temperature : TemperatureReq;
                requirement security    : SecurityReq;
            }
        }

        // ---------- Производные требования ----------
        requirement npuPerf      : NpuPerfReq;
        requirement ispThrough   : IspThroughputReq;
        requirement memBandwidth : MemoryBandwidthReq;
        requirement hwEncoder    : HwEncoderReq;
        requirement hwCrypto     : HwCryptoReq;

        dependency deriveNpu    from npuPerf      to spec.functional.detection, spec.performance.detectionRate;
        dependency deriveIsp    from ispThrough   to spec.functional.videoInput;
        dependency deriveMem    from memBandwidth to spec.functional.videoInput, spec.functional.encoding;
        dependency deriveEnc    from hwEncoder    to spec.functional.encoding, spec.physical.power;
        dependency deriveCrypto from hwCrypto     to spec.physical.security;

        // ---------- Тест-кейсы ----------
        verification def DetectionTest {
            doc /* Эталонный видеонабор: точность распознавания */
            subject soc : VideoSurveillanceSoC;
            objective { verify spec.functional.detection; }
        }
        verification def LatencyTest {
            doc /* Метка времени кадра -> время события тревоги */
            subject soc : VideoSurveillanceSoC;
            objective { verify spec.performance.alarmLatency; }
        }
        verification def PowerTest {
            doc /* Замер потребления при полной нагрузке */
            subject soc : VideoSurveillanceSoC;
            objective { verify spec.physical.power; }
        }
    }
}
