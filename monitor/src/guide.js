/* Topic and paragraph pairs keep both languages searchable without a network. */
const guide=(()=>{
  const topics=[
    ['start','wave','Getting started','Начало работы',[
      ['Your first measurement','Первое измерение',
        'The yellow Demo badge means the readings are simulated. Click the badge to try other modes or open a file. You can explore the entire graph without connecting a meter.',
        'Жёлтая плашка «Демо» означает, что показания смоделированы. Нажмите на неё, чтобы выбрать другой режим или открыть файл. График можно изучать без прибора.'],
      ['Switch to your meter','Перейти к прибору',
        'Enable USB DATA on the meter and select a measurement. Connect a data cable, click Connect USB and select VlasovLab ST2. Look for the USB badge before using a reading. Set the frequency and test level on the meter.',
        'Включите USB DATA на пинцете и выберите режим измерения. Подключите кабель с линиями данных, нажмите «Подключить USB» и выберите VlasovLab ST2. Проверьте, что появилась плашка USB. Частоту и уровень сигнала задайте на приборе.'],
      ['Language and layout','Язык и вид окна',
        'The button in the top right shows the current language. Click EN to switch to Russian or RU to switch to English. English is the default. The browser remembers your choice when local storage is available.',
        'Кнопка справа вверху показывает текущий язык. Нажмите EN для перехода на русский или RU для возврата к английскому. При первом запуске выбран английский. Браузер запоминает выбор, если доступно локальное хранилище.'],
      ['Make room for the graph','Как увеличить график',
        'Hide the panorama with the arrow at the right end of the toolbar. Collapse the log with the arrow beside Save session. Hover over any icon for its name. F expands the graph.',
        'Стрелка в правом конце панели скрывает панораму, стрелка рядом с «Сохранить сеанс» сворачивает журнал. Наведите мышь на значок, чтобы увидеть его название. Клавиша F разворачивает график.']
    ]],
    ['usb','usb','USB connection','Подключение USB',[
      ['USB unavailable','USB недоступен',
        'Extract both files from the ZIP first. On Windows run ST2-Monitor.cmd next to ST2-Monitor.html. Or open the HTML file directly in desktop Chrome or Edge. Firefox and WebKit can display recordings and demos without WebHID.',
        'Сначала распакуйте оба файла из ZIP. В Windows запустите ST2-Monitor.cmd рядом с ST2-Monitor.html. Можно открыть HTML напрямую в настольном Chrome или Edge. В Firefox и WebKit доступны деморежим и просмотр записей без WebHID.'],
      ['Device missing from the list','Прибора нет в списке',
        'Check the cable, power and USB DATA setting. Start the meter if it is only charging. This monitor expects VlasovLab ST2 firmware with ST2B reports. Stock FNIRSI 1.5.5 and older DIAG builds use other protocols.',
        'Проверьте кабель, питание и настройку USB DATA. Если видна только зарядка, включите прибор. Нужна прошивка VlasovLab ST2 с пакетами ST2B. Заводская FNIRSI 1.5.5 и старые DIAG используют другие протоколы.'],
      ['Permission or connection lost','Нет разрешения или пропала связь',
        'Allow HID access in the browser. Close another app using the meter if it has exclusive access. Click Reconnect or choose another device from the source menu. A disconnect ends recording. Start Record again after reconnecting.',
        'Разрешите браузеру доступ к HID. Если прибор занят другой программой, освободите его. Нажмите «Подключить снова» или выберите другой прибор в меню источника. При обрыве запись завершается. После переподключения начните её снова.'],
      ['No new readings','Нет новых показаний',
        'Return to a measurement on the device, release HOLD and exit CAL TX. If the timeline is visible, return to Live view. Diagnostics shows the most recent packet and any receive errors.',
        'Вернитесь в режим измерения на приборе, снимите HOLD и выйдите из CAL TX. Если видна шкала воспроизведения, вернитесь к текущим данным. В «Диагностике» видны последний пакет и ошибки приёма.']
    ]],
    ['plot','cursor','Graph and readings','График и показания',[
      ['Choose quantities','Выбор величин',
        'Click a colored channel name above the graph. Cyan uses the left axis and pink uses the right. Raw and smoothed voltage share an automatic scale. Statistics and the reference line follow the first channel.',
        'Нажмите на цветное название канала над графиком. Бирюзовая кривая использует левую шкалу, розовая — правую. Для напряжения до и после сглаживания автоматическая шкала общая. Статистика и эталон относятся к первому каналу.'],
      ['Inspect an interval','Просмотр участка',
        'Hover to read a point. Click a trace or log row to pause at that packet. Drag across the graph to zoom. C adds two movable cursors. The target button sets a reference and optional tolerance in percent.',
        'Наведите мышь на точку. Щёлкните по кривой или строке журнала для паузы на этом пакете. Выделите участок мышью для увеличения. Клавиша C добавляет два курсора. Кнопка с мишенью задаёт эталон и допуск в процентах.'],
      ['Compare two readings','Сравнение двух отсчётов',
        'Press C to pause the graph and place cursors A and B. Drag either line. Δt is the interval from A to B. Each other difference is the value at B minus the value at A. Press C again to hide both cursors. Resume the live view with Space.',
        'Нажмите C, чтобы остановить график и поставить курсоры A и B. Перетащите любую линию. Δt показывает время от A до B. Разность по каждому каналу равна значению в B минус значение в A. Клавиша C убирает курсоры. Пробел возобновляет просмотр.'],
      ['Reference and tolerance','Эталон и допуск',
        'Click the target to compare the first channel against a known value. Set a percentage tolerance if needed. Click the target again to edit, or Remove reference above the graph to finish the comparison.',
        'Нажмите мишень, чтобы сравнить первый канал с известным значением. При необходимости задайте допуск в процентах. Ещё одно нажатие мишени открывает настройки. Кнопка «Убрать эталон» над графиком выключает сравнение.'],
      ['Markers and events','Метки и события',
        'Click a point to select it or stay live to mark the newest reading. Click Marker or press M, enter a note and save. You can also use the bookmark in a table row. Clear the note to remove a marker. Events are logged automatically, including mode changes and packet gaps.',
        'Щёлкните по точке графика или оставьте просмотр в реальном времени для метки на последнем отсчёте. Нажмите «Метка» или M, введите комментарий и сохраните. В строке таблицы есть значок закладки. Очистите текст существующей метки, чтобы убрать её. Смена режима, разрывы потока и другие события попадают в журнал автоматически.'],
      ['Small inductors and SWEEP','Малые индуктивности и SWEEP',
        'On supported firmware the VlasovLab method in manual L can switch to 100 kHz and 0.6 V for small inductors. Check the actual test conditions beside the reading. In SWEEP, choose a frequency above the graph to follow one row over time.',
        'В поддерживаемых прошивках метод VlasovLab в ручном режиме L может включать 100 кГц и 0,6 В для малых индуктивностей. Фактические условия видны рядом с показанием. В SWEEP выберите частоту над графиком, чтобы проследить одну строку во времени.'],
      ['Gaps and HOLD','Разрывы и HOLD',
        'HOLD freezes a result on the meter. Pause freezes this display only. OPEN and LIMIT reports are kept in the log and excluded from measurement statistics.',
        'HOLD фиксирует результат на пинцете. «Пауза» останавливает только просмотр на ПК. Пакеты OPEN и LIMIT остаются в журнале и исключаются из статистики измерений.']
    ]],
    ['scope','scope','Scope and DC','Осциллограф и DC',[
      ['Scope · Capture J1','Scope · Захват J1',
        'On the meter open VOLTAGE. In the top field, use the arrows to select Scope, then release HOLD. On the PC press S. Monitor shows window summaries at 10 Hz. Scope shows 400 ADC samples per frame. Volts uses the measured PA2 reference, gain and Q15 calibration. Select ADC codes for the original samples.',
        'На приборе откройте VOLTAGE. В верхнем поле стрелками выберите Scope и снимите HOLD. На ПК нажмите S. Монитор показывает сводки окон с частотой 10 Гц. В осциллографе видны 400 отсчётов АЦП. Для пересчёта в вольты используются измеренная опора PA2, усиление и калибровка Q15. «Коды АЦП» показывают исходные отсчёты.'],
      ['Timebase and trigger','Развёртка и синхронизация',
        'Choose 10 µs/div to 200 ms/div, J1 gain ×1 to ×32 and an edge or Free run. Press Apply once. Settings are confirmed by the next matching frame. A slow sweep may take two seconds. Each division spans 40 sample steps. Fs is the sample rate. T marks a detected edge at #100. Without an edge the meter returns a free-running frame. Reduce gain if CLIP appears.',
        'Выберите от 10 мкс/дел до 200 мс/дел, усиление J1 от ×1 до ×32 и направление фронта или свободный ход. Нажмите «Применить». Программа проверит параметры по ответному кадру. На медленной развёртке заполнение занимает до двух секунд. В делении 40 шагов. Fs — частота дискретизации. T обозначает обнаруженный фронт на отсчёте № 100. Если фронта нет, прибор возвращает свободный кадр. При CLIP уменьшите усиление.'],
      ['Y scale in Volts','Шкала Y в вольтах',
        'For Scope, Y Auto shows the current volts per division. Choose a fixed step from 5 mV/div to 20 V/div to compare frames with zero in the middle. At 50 mV/div the PC shows ±200 mV (four divisions each way), the meter ±100 mV (two). If Y outside scale appears, increase the step or choose Auto. Arrows mark the side that ran out of space. CLIP means the ADC reached its limit. Changing Y only affects this tab and works during Repeat, in AI Mode and in files.',
        'В Scope рядом с «Вольты» видна текущая цена деления Y. Чтобы сравнить кадры, вместо «Авто» выберите от 5 мВ/дел до 20 В/дел. Ноль по центру. При 50 мВ/дел на ПК видно ±200 мВ (по четыре деления), на пинцете ±100 мВ (по два). При сообщении «За шкалой Y» увеличьте цену деления или выберите «Авто». Стрелки укажут, где сигнал вышел за границу. CLIP означает перегрузку АЦП. Шкала действует только в этой вкладке и сохраняется при повторе, в AI Mode и при просмотре файлов.'],
      ['Compare and save frames','Сравнение и сохранение кадров',
        'Drag to zoom. Double-click to reset. Select A↔B and drag either line to compare samples. The reciprocal of the time difference gives frequency when the marks are one period apart. The ƒ estimate requires regular crossings. CSV saves the selected frame. For direct USB, Record frames starts a series and Save frames downloads it. In AI Mode with --scope use the recording controls. Open a .scp1.jsonl, .hid or CSV with the folder button.',
        'Растяните участок мышью, двойной щелчок вернёт исходный масштаб. Нажмите A↔B и перетаскивайте линии для сравнения отсчётов. Если метки стоят через один период, обратная величина интервала даёт частоту. Для оценки ƒ нужны регулярные переходы. CSV сохраняет выбранный кадр. При прямом USB нажмите «Запись кадров», затем «Сохранить кадры». В AI Mode с --scope используйте управление записью. Кнопка с папкой открывает .scp1.jsonl, .hid и CSV.'],
      ['Voltage, LPF and Trend','Напряжение, LPF и Trend',
        'In V, Scope shows a short window of 32 measurements at the original device timestamps. To follow voltage for longer, turn off LPF in VOLTAGE SETUP. V FILTER OFF marks raw monitor updates up to 50 times per second. A gap stays a gap. Trend also supports 2 s. Each of the 250 columns spans 8 ms. In TREND SETUP → TRACE, LIVE shows the latest voltage in large digits. HOLD reads the last sample in the selected column. MIN/MAX retains peaks and AVG shows the mean.',
        'В режиме V осциллограф показывает короткое окно из 32 измерений по меткам времени прибора. Для длительного наблюдения отключите LPF в VOLTAGE SETUP. При V FILTER OFF монитор получает до 50 значений в секунду и оставляет пропуски на графике. В Trend доступно окно 2 с. На экране прибора ему соответствуют 250 столбцов по 8 мс. В TREND SETUP → TRACE выберите LIVE для крупного показания напряжения. В HOLD видно последнее значение в столбце под курсором. MIN/MAX сохраняет пики, AVG показывает среднее.'],
      ['Read the cursor','Строка под графиком',
        'The first number is time. The next number, marked #, is the ADC sample index within the block, starting at 0. Aligned U, I and J1 windows share it. Cyan is voltage, pink is current and yellow is J1. The green pair shows an index in the repeating DAC table and its programmed value. Its step and length can differ from the ADC window. Hover over a value for its channel and raw code.',
        'Первое число — время. Затем идёт номер отсчёта АЦП в блоке, начиная с #0. При совмещении окон у U, I и J1 он общий. Голубой цвет обозначает напряжение, розовый — ток, жёлтый — J1. Зелёная пара показывает номер и значение в повторяющейся таблице ЦАП. У неё свой шаг и длина. Наведите мышь на число, чтобы узнать канал и исходный код.'],
      ['Show or hide a channel','Включение и выключение каналов',
        'Click a channel card to hide or restore a trace. At least one remains visible. Hover over J1 for its ADC range and reference. To return to the main graph, click Monitor or press Esc. Click the language code in the header to switch languages.',
        'Нажимайте на карточки каналов, чтобы скрывать и возвращать кривые. На графике остаётся хотя бы один канал. Наведите мышь на J1, чтобы увидеть диапазон кодов и опору. Для возврата к основному графику нажмите «Монитор» или Esc. Чтобы сменить язык, нажмите на его обозначение вверху.'],
      ['Capture raw samples','Захват исходных отсчётов',
        'Press S on Monitor. With compatible SCP1 firmware and an active measurement, Scope requests a frame. Capture takes another one. Repeat refreshes until stopped. Check the source label. The 10 Hz waveform is simulated. SCOPE is experimental and may distort the waveform.',
        'Нажмите S на вкладке «Монитор». При активном измерении с прошивкой SCP1 откроется захват. «Захват» получает ещё один кадр, «Повтор» обновляет его до остановки. Сверьте источник. Синусоида 10 Гц в примере сгенерирована. SCOPE работает в экспериментальном режиме и может искажать форму сигнала.'],
      ['Read the traces','Чтение осциллограмм',
        'U and I show 400 ADC codes each. J1 depends on the active firmware and measurement. Aligned windows compares sequential acquisitions at a common start. Acquisition order shows their timing. If there are two blocks, the meter uses U and I from the last block. DAC shows the programmed drive table.',
        'U и I содержат по 400 кодов АЦП. Доступность J1 зависит от прошивки и режима. «Совместить окна» совмещает начало последовательных захватов. «В порядке захвата» учитывает время каждого окна. Из двух блоков в расчёт идут U и I последнего. DAC показывает заданную таблицу возбуждения.'],
      ['EXT VOLT GUARD · 1.10.0 RC3','EXT VOLT GUARD · 1.10.0 RC3',
        'When connected to a PC via USB, readings may be distorted and the external voltage warning may fail to appear. Do not rely on automatic cutoff. Disconnect power and fully discharge capacitors before testing components. SETTINGS → EXT VOLT GUARD → OFF disables all checks, including the 2.5 V cutoff. With Ext Volt ON in LCR, Scope opens the measured J1 block. The yellow J1 button toggles the trip outline without changing readings or scale. The browser remembers the setting. The J1 selector lets you inspect the start independently of U and I. The first block has no trip outline when the meter uses a later block.',
        'При подключении к ПК по USB показания могут искажаться, а предупреждение о внешнем напряжении может не появиться. Не полагайтесь на автоматическую отсечку. Перед проверкой компонентов обесточьте цепь и полностью разрядите конденсаторы. Пункт SETTINGS → EXT VOLT GUARD → OFF отключает все проверки, включая предел 2,5 В. При выборе ON в LCR сразу виден измерительный блок J1. Жёлтая кнопка J1 включает и скрывает рамку отсечки. Масштаб и показания сохраняются. Браузер запоминает выбор. Начало захвата J1 можно посмотреть отдельно от U и I. Если прибор использует более поздний блок, на первом рамки нет.'],
      ['Read the J1 card','Показания J1',
        'Sample numbers start at zero. At 100 Hz, 120 Hz and 1 kHz, DC and trip use samples 260–299 of block 1. At 10 kHz and 100 kHz, DC and p-p use all 400 samples of block 4 or 15. The outline covers the last 200 or 40 samples used for trip. Trip mean always uses measured PA2, even after Zero J1. The ! flag comes from the meter.',
        'Нумерация отсчётов начинается с нуля. На 100, 120 Гц и 1 кГц для DC и отсечки служат отсчёты 260–299 блока 1. На 10 и 100 кГц DC и размах вычисляются по всем 400 отсчётам блока 4 или 15. В рамке последние 200 или 40 отсчётов для отсечки. Среднее в рамке всегда отсчитывается от измеренной PA2, даже после «Ноль J1». Флаг «!» передаёт прибор.'],
      ['Read volts and amps','Напряжение и ток',
        'Select Volts and amps in place of ADC codes. Read U on the cyan scale and I on the pink scale. Each card shows the signed mean (DC), peak-to-peak span and range of the displayed block. Hover over a cursor value for the original code. For AC, subtract 2048 or the saved channel zero, multiply by 3.3 V / 4095 and divide by the channel gain. For current, also divide by Rref in ohms. These are nominal estimates before calibration. The sign follows the ADC. A trace near the ADC rail may be clipped.',
        'Вместо «Коды АЦП» выберите «Вольты и амперы». Шкала U голубая, I розовая. В карточках видны среднее со знаком (DC), размах p-p и диапазон выбранного блока. Наведите мышь на значение под графиком, чтобы увидеть исходный код. Для переменного сигнала из кода вычитается 2048 или сохранённый ноль канала. Разность умножается на 3,3 В / 4095 и делится на усиление канала. Для тока результат дополнительно делится на Rref в омах. Это оценка до калибровки. Знак соответствует полярности АЦП. У границы АЦП возможен срез вершин.'],
      ['Inspect individual samples','Отдельные отсчёты',
        'Click the Lines / Points button to switch views. Points shows only ADC samples. The DAC table disappears because it describes the drive signal. DC values remain visible. Drag to zoom in, then use the arrow keys to step between samples. Neither setting changes the exported raw codes.',
        'Кнопка «Линии» / «Точки» меняет вид графика. В режиме «Точки» видны только отсчёты АЦП. Таблица ЦАП скрывается, так как она задаёт возбуждение. Значения DC остаются на экране. Выделите участок мышью и перемещайтесь по отсчётам стрелками. В CSV сохраняются исходные коды при любом отображении.'],
      ['Separate J1 offset from amplitude','Смещение и размах J1',
        'For a marked LCR J1 ×1 frame choose Auto, ADC codes or a fixed step such as 500 mV/div. Read the yellow scale on the right. The solid line marks zero and the dashed line marks the mean. DC is the signed shift from zero. The p-p value is the difference between the highest and lowest samples. DC and span use the warning window in the Ext Volt block. Older recordings without a marked window use the last cycle of the selected block.',
        'В кадре LCR с меткой J1 ×1 выберите «Авто», «Коды АЦП» или фиксированный шаг, например 500 мВ/дел. Жёлтая шкала справа. Сплошная линия показывает ноль, пунктирная — среднее. DC показывает сдвиг среднего относительно нуля со знаком, p-p — разность максимума и минимума. В блоке Ext Volt для DC и размаха используется окно предупреждения. В старых записях без разметки используется последний период выбранного блока.'],
      ['Choose a J1 reference','Выбор нуля J1',
        'At ×1 the estimate uses 220/13 mV per code. An ordinary SCP1 frame uses nominal code 2048. A marked quiet capture can supply a measured PA2 reference. Zero J1 stores the selected interval’s mean across U/I gain and range changes. The × beside it restores the frame reference. This comparison affects only the display. It cannot establish calibrated tip voltage or change Ext Volt.',
        'При усилении ×1 для оценки принято 220/13 мВ на код. Для обычного SCP1 условный ноль равен 2048. В кадре с помеченной паузой возбуждения может передаваться измеренная опора PA2. «Ноль J1» сохраняет среднее выбранного интервала при смене диапазона и усилений U/I. Крестик рядом возвращает опору кадра. Сравнение на экране не даёт калиброванного напряжения на щупах и не меняет работу Ext Volt.'],
      ['Replay an AI capture','Просмотр записи AI',
        'Open a .scp1.jsonl file with the folder button. Scope starts at the last complete frame. Enter a recorded frame number and press Enter, then step with the arrows. This opens a snapshot of the file. Reopen it to see newer frames. CSV exports the selected raw frame with its original ADC codes.',
        'Откройте файл .scp1.jsonl кнопкой с папкой. Появится последний полный кадр. Введите номер кадра из записи, нажмите Enter и листайте стрелками. Для просмотра новых кадров снова откройте файл. Кнопка CSV сохраняет выбранный кадр с исходными кодами АЦП.'],
      ['Check DC offset','Проверка смещения DC',
        'In AC, Δ starts as the mean minus code 2048. To compare with a known zero, capture a reference, click Set zero and capture again with the same settings and gains. This changes only the display. ADC bias alone does not establish voltage at the tips. V mode shows only J1 with 32 timestamped PA1 results. PA2 supplies the reference before calibration.',
        'На переменном сигнале Δ равна среднему коду минус 2048. Снимите кадр на известном нуле, нажмите «Задать ноль» и повторите захват при тех же настройках и усилениях. Это меняет только отображение. По одному смещению АЦП нельзя судить о напряжении на щупах. В режиме V видна только J1 с 32 результатами PA1 по меткам времени. PA2 служит опорой для пересчёта до калибровки.'],
      ['Save a waveform','Сохранение осциллограммы',
        'Click a channel to hide it. Drag to zoom and double-click to reset. Save the selected frame with CSV in Scope. Use the folder here to reopen a scope CSV or legacy 1 kHz U/I/J1 diode file. Browser measurement recordings do not include these frames.',
        'Нажмите на канал, чтобы скрыть его. Выделите участок для увеличения, двойной щелчок вернёт весь кадр. Кнопка CSV в осциллографе сохраняет выбранный кадр. Здесь же через папку откройте CSV осциллографа или диодного теста U/I/J1 на 1 кГц. В обычную запись измерений браузера эти кадры не входят.']
    ]],
    ['files','folder','Recording and files','Запись и файлы',[
      ['Record a run','Запись серии',
        'Record saves new packets from this moment. M adds a marker to the selected packet. Stop completes the recording in Sessions. Pausing the graph keeps acquisition running. Save session stores the full current log, including earlier packets.',
        '«Запись» сохраняет новые пакеты с момента нажатия. M ставит метку на выбранном пакете. «Стоп» завершает запись в «Сеансах». На паузе графика сбор продолжается. «Сохранить сеанс» сохраняет весь текущий журнал, включая более ранние пакеты.'],
      ['Keep a portable copy','Перенос на другой компьютер',
        'Export → All packets saves measurements and notes to CSV. Other options save fresh readings, markers or a PNG of the graph. Local sessions belong to this browser profile. Export before clearing browser data or moving to another computer.',
        '«Экспорт» → «Все пакеты» сохраняет измерения и метки в CSV. Можно выгрузить только новые отсчёты, метки или PNG графика. Локальные сеансы хранятся в профиле браузера. Выгрузите их до очистки данных или переноса на другой ПК.'],
      ['Open and replay','Открытие и воспроизведение',
        'Drop a measurement CSV, HID or .st2ai file into the main window, or use Open file. Choose Play and adjust playback speed. A session holds 120,000 packets. The main file limit is 64 MiB. Open waveform CSV files inside Scope.',
        'Перетащите CSV измерений, HID или .st2ai в главное окно или нажмите «Открыть файл». Запустите воспроизведение и выберите скорость. Сеанс вмещает 120 000 пакетов, предел файла в главном окне — 64 МиБ. CSV осциллограмм открывайте внутри осциллографа.'],
      ['If storage is unavailable','Если хранилище недоступно',
        'Use Export to save a CSV immediately. Check private browsing and site storage settings. Leave this tab open until the export is complete.',
        'Сразу сохраните CSV через «Экспорт». Проверьте настройки приватного режима и разрешения на хранение данных. Дождитесь окончания выгрузки перед закрытием вкладки.']
    ]],
    ['diagnostics','chip','Diagnostics','Диагностика',[
      ['When to use Diagnostics','Когда открыть диагностику',
        'For gaps, check the USB packet count and receive errors. For unstable readings, check the supply, ADC minimum and maximum, gain and clipping. Packet is the device sequence number. Device time counts from startup. The ADC window has its own timestamp, so it may be older than the displayed reading. Use Oscilloscope to see individual samples.',
        'При пропусках посмотрите номер пакета и ошибки приёма USB. Если показания нестабильны, проверьте питание, минимум и максимум АЦП, усиления и перегрузку. «Пакет» — порядковый номер сообщения прибора. Время прибора отсчитывается от запуска. У окна АЦП своя метка времени, и оно может быть старше текущего измерения. Отдельные отсчёты видны в осциллографе.'],
      ['Check the signal path','Проверка сигнала',
        'Read via USB retrieves the latest ADC range, gain, clipping and motion data in ST2BLOG. Compare device and ADC times. During browser recording this runs automatically. Older firmware may return only a short recording acknowledgement.',
        '«Считать с USB» запрашивает последний диапазон АЦП, усиления, перегрузку и данные движения через ST2BLOG. Сравните время прибора и окна АЦП. Во время записи опрос идёт автоматически. Старые прошивки могут отвечать только подтверждением записи.'],
      ['External voltage','Внешнее напряжение',
        'Compatible firmware marks an Ext Volt event with HOLD and LIMIT. The monitor shows the last probe values and threshold in mV. These are diagnostic fields, excluded from impedance calculations. The monitor cannot infer guard support from a J1 trace.',
        'При срабатывании Ext Volt совместимая прошивка передаёт HOLD и LIMIT со специальной меткой. Монитор показывает последние пробы и порог в мВ. Эти данные исключены из расчётов импеданса. По наличию J1 нельзя определить поддержку защиты.'],
      ['Calibration transfer','Передача калибровки',
        'Finish your recording first. Choose CAL TX on the meter. Wait for two matching passes, then download the tables or comparison CSV. Exit CAL TX on the meter to resume measurements.',
        'Сначала завершите запись. Выберите CAL TX на приборе. Дождитесь двух совпавших проходов, скачайте таблицы или CSV сравнения. Выйдите из CAL TX на пинцете, чтобы продолжить измерения.']
    ]],
    ['ai','radio','AI Mode','AI Mode',[
      ['Shared view','Общий экран',
        'AI Mode requires the separate project tools, Python and hidapi. ST2-AI.cmd starts a local USB recorder and a shared view. An assistant can mark the same session. Opening a .st2ai file in this window shows a saved snapshot.',
        'Для AI Mode нужны отдельные инструменты проекта, Python и hidapi. ST2-AI.cmd запускает локальную запись USB и общий экран. Ассистент может добавлять метки в тот же сеанс. Если открыть .st2ai в этом окне, будет виден сохранённый снимок.'],
      ['Three independent controls','Три независимых действия',
        'Pause freezes the display. Record and Stop control browser sessions. Pause AI recording suspends writing the AI archives while live preview continues. Stop the separate recorder with ST2-AI.cmd stop.',
        '«Пауза» останавливает просмотр. «Запись» и «Стоп» управляют сеансом браузера. «Пауза записи AI» приостанавливает запись архивов AI, просмотр продолжается. Чтобы завершить отдельную запись, выполните ST2-AI.cmd stop.'],
      ['USB and recording status','Связь с прибором и запись',
        'USB live means fresh ST2B packets are arriving. In Scope, check that the frame number advances. AI recording paused keeps the preview running. Display paused freezes your view. If USB responds but ST2B stops, the recorder reopens HID and requests fresh frames automatically. Reconnect the cable if the warning persists.',
        '«USB подключён» означает, что поступают свежие пакеты ST2B. В осциллографе проверьте, растёт ли номер кадра. При паузе записи AI просмотр продолжается. Пауза просмотра удерживает кадр на экране. Если USB отвечает, но нет ST2B, программа сама переоткроет HID и запросит новые кадры. Если предупреждение остаётся, переподключите кабель.'],
      ['After restarting AI Mode','После перезапуска AI Mode',
        'The live window follows the next session on the same local port for five minutes. If you paused the display or have unsaved edits, use Open new AI session. If the old window stays offline, run ST2-AI.cmd to reopen the active session.',
        'В течение пяти минут окно просмотра может перейти в следующий сеанс на том же локальном порту. При остановленном просмотре или несохранённых правках нажмите «Открыть новый сеанс AI». Если старое окно осталось без связи, запустите ST2-AI.cmd, чтобы открыть действующий сеанс.'],
      ['Shared oscilloscope','Общий осциллограф',
        'For live frames start the recorder with --scope from the project folder. Use the shared window while that recorder owns USB.',
        'Для живых осциллограмм запустите запись из папки проекта с параметром --scope. Пока запись управляет USB, используйте общее окно.',
        'python -B -X utf8 pc/ai.py start --scope']
    ]],
    ['keys','keyboard','Keyboard shortcuts','Клавиши',[
      ['F1 / ?','F1 / ?','Open Help','Открыть справку'],
      ['Space','Пробел','Pause or resume the display','Пауза или продолжение просмотра'],
      ['R','R','Start or stop recording','Начать или остановить запись'],
      ['M','M','Mark the selected packet','Добавить метку к пакету'],
      ['← / →','← / →','Step through packets or inspect samples in Scope','Перейти к соседнему пакету или отсчёту в осциллографе'],
      ['C','C','Toggle graph cursors','Показать или убрать курсоры'],
      ['F','F','Expand or restore the graph','Развернуть или свернуть график'],
      ['S','S','Open Scope from Monitor','Открыть осциллограф из монитора'],
      ['Esc','Esc','Close a window or return to the previous graph view','Закрыть окно или вернуться к прежнему виду графика']
    ]]
  ];
  const modal=$('guide'),input=$('guideQuery'),links=$('guideLinks'),body=$('guideText');
  const message=(en,ru)=>lang==='ru'?ru:en;
  let active;
  const keywords={
    scope:'осциллограмма осциллограммы осциллограф оцифровка синусоида постоянка сдвиг ток смещение waveform oscilloscope offset current SCP1 рамка рамки окна защита PRE PC15',
    start:'язык русский английский language english russian компактный компактно compact баннер',
    usb:'подключение подключить кабель браузер connection connect WebHID Windows',
    plot:'приближение увеличение эталон курсоры метка метки события markers events zoom cursors',
    files:'экспорт импорт сеанс архив запись сохранение файлы export import save session archive',
    diagnostics:'перегрузка калибровка диагностика защита Ext Volt DC Guard calibration diagnostics',
    keys:'горячие клавиши сочетания hotkeys shortcut'
  };
  const normalize=s=>s.toLowerCase().replaceAll('ё','е');
  function render(){
    const l=lang==='ru'?1:0;
    const words=normalize(input.value.trim()).split(/\s+/);
    const matches=topics.filter(row=>{
      const all=normalize(row.slice(2).flat(2).join(' ')+' '+(keywords[row[0]]||''));
      return words.every(w=>all.includes(w));
    });
    if(!matches.some(t=>t[0]===active)){
      const preferred=matches.find(t=>words.every(w=>normalize(t[2]+' '+t[3]+' '+(keywords[t[0]]||'')).includes(w)));
      active=(preferred||matches[0])?.[0];
    }
    const topic=matches.find(t=>t[0]===active);
    const focused=links.contains(document.activeElement);
    links.replaceChildren(...matches.map(([id,path,en,ru])=>{
      const b=document.createElement('button');
      b.innerHTML=icon(path)+esc(message(en,ru));
      b.setAttribute('aria-controls','guideText');
      if(id===active)b.setAttribute('aria-current','page');
      b.onclick=()=>{active=id;render();};
      return b;
    }));
    const topicsMenu=$('guideTopics');
    topicsMenu.replaceChildren(...matches.map(([id,path,en,ru])=>new Option(message(en,ru),id,false,id===active)));
    topicsMenu.disabled=!topic;
    if(!topic){
      body.innerHTML='<h3>'+message('No matching topic','Раздел не найден')+'</h3><p>'+
        message('Try USB, CSV, DC or Scope.','Попробуйте USB, CSV, DC или «Осциллограф».')+'</p>';
      return;
    }
    const current=links.querySelector('[aria-current]');
    if(focused)current.focus({preventScroll:true});
    if(modal.open && current.offsetWidth)current.scrollIntoView({block:'nearest',inline:'nearest'});
    const scopePage=$('scope');
    const context=active==='scope' && !scopePage.hidden && !scopePage.classList.contains('waitingFrame') && scopePage.dataset.info?
      '<section class="frameHelp"><h4>'+message('Selected frame','Выбранный кадр')+'</h4><p>'+
      esc(scopePage.dataset.info)+'</p><p id="scopeNote">'+esc(scopePage.dataset.note)+'</p></section>':'';
    body.innerHTML='<h3>'+esc(topic[2+l])+'</h3>'+context+topic[4].map(row=>
      active==='keys'?'<div class="guideKey"><kbd>'+esc(row[l])+'</kbd><span>'+esc(row[2+l])+'</span></div>':
      '<section><h4>'+esc(row[l])+'</h4><p>'+esc(row[2+l])+'</p>'+
      (row[4]?'<code>'+esc(row[4])+'</code>':'')+'</section>').join('');
    body.scrollTop=0;
  }
  function labels(){
    $('guideTitle').querySelector('span').textContent=message('Monitor help','Справка монитора');
    const t=message('Search help','Поиск по справке');
    input.placeholder=t;input.setAttribute('aria-label',t);
    for(const el of [links,$('guideTopics')])el.setAttribute('aria-label',message('Topics','Разделы'));
    $('guideLanguage').textContent=message('Русский','English');
    $('guideLanguage').lang=message('ru','en');
    render();
  }
  function open(id){
    if(modal.open)return;
    closeMenu();
    active=id || (!$('scope').hidden?'scope':state.tab==='diagnostics'?'diagnostics':state.tab==='history'?'files':state.type==='shared'?'ai':'start');
    input.value='';
    modal.showModal();labels();
    $('guideClose').focus({preventScroll:true});
  }
  $('guideLanguage').onclick=()=>{$('language').click();labels();};
  $('guideClose').onclick=()=>modal.close();
  $('guideTopics').onchange=e=>{active=e.target.value;render();};
  input.oninput=()=>{if(input.value.trim())active=null;render();};
  input.onkeydown=e=>{
    if(e.key==='Enter' && active)body.focus();
    if(e.key==='Escape' && input.value){e.preventDefault();input.value='';render();}
  };
  return {open};
})();
