# UI/UX çalışma kayıt defteri

## Çalışma kuralları

- Yalnızca kendi UI/UX değişikliklerimi yap ve kaydet; diğer çalışanların dosyalarını koru.
- Her kullanıcı iş talimatından önce ilgili dosyaların mevcut içeriğini, SHA-256 özetlerini ve yeni eklenecek dosyaları proje dışındaki kalıcı yedekte kaydet.
- Her işlemden sonra eklenen/değişen dosyaları, son özetlerini, gerekçeyi ve doğrulama sonucunu kaydet.
- Geri alma kapsamı: Kullanıcının geri almak istediği iş mesajından sonra yapılan kendi değişikliklerim. Geri alma mesajının kendisini başlangıç sayma. Hedef belirsizse son iş talimatını esas al, belirsizliği açıkça belirt.
- Geri alırken dosyanın güncel içeriğini benim işlem sonu kaydımla karşılaştır. Başkası değiştirmişse eski kopyayı üzerine yazma; metinde yalnızca kendi değişikliğini ayırarak geri al. İkili dosyada güvenle ayrılamıyorsa durumu bildir.
- Toplu git reset/clean/checkout ile geri alma yapma. Önceden var olan ve izlenmeyen dosyaları silme.
- Geri alma işlemini de bu deftere ekle; kayıt geçmişini silme.

## Önceki çalışmalar (bu kayıt talimatından önce)

1. Content/UIUX/Maps/L_UIUX_Workbench.umap oluşturuldu. Haritaya özel GameModeBase seçildi. Mevcut haritalar ve proje ayarları değiştirilmedi. Harita Unreal 5.8 komut satırı ile tekrar yüklenerek doğrulandı: 0 hata, 0 uyarı. Editörü bu haritayla başlatma komutu çalıştırıldı; görsel açılış doğrulanmadı.
2. Content/UIUX/Design/UIUX_Style_Guide_TR.md eklendi. Silksong referanslı ekran, renk, hareket ve Common UI tasarım önerileri içerir. Henüz widget veya efekt uygulanmadı.

## Kayıt talimatı — 2026-12-11 19:56 +03:00

- Başlangıç: Git tarafından izlenen dosyalarda değişiklik yok; Content/UIUX/ izlenmiyor.
- Önceki iki UI/UX dosyasının tam kopyaları ve SHA-256 özetleri korundu.
- Yedek: /home/eurus/.local/share/erashu-uiux-history/20261211-195653/
- Eklenen dosya: Content/UIUX/Design/WORK_LOG_TR.md (bu defter).
- Oyun varlıkları veya proje ayarlarında değişiklik yapılmadı.
- Sınır: Önceki işlerin işlem öncesi yedeği yok; yalnızca bu tarihteki durum saklandı. Bundan sonraki işler mesaj bazında kayıt altına alınacak.

## İş: “çalışmaya başla” + “Common UI'ı ekleyebilirsin” — 2026-12-11

- İşlem öncesi kontrol noktası: /home/eurus/.local/share/erashu-uiux-history/20261211-start-commonui.
- İzin verilen proje ayarları: ErashuJam.uproject dosyasına CommonUI eklendi; Config/DefaultEngine.ini içine CommonGameViewportClient seçimi eklendi. Diğer ayarlar ve varsayılan harita korundu.
- Değişen önceki varlık: Content/UIUX/Maps/L_UIUX_Workbench.umap; yalnızca bu levelde BP_UIUX_PreviewHost eklendi.
- Yeni varlıklar: Widgets/WBP_UIUX_Workbench, Widgets/WBP_UIUX_Button, Styles/BP_UIUX_ButtonStyle, Blueprints/BP_UIUX_PreviewHost (tamamı Content/UIUX altında).
- Altı ekran: ana menü, örnek HUD, duraklatma, üç uzuv kartı, oyun sonu ve ayarlar için yer tutucu.
- Gerçek CommonActivatableWidget ve CommonButtonBase kullanıldı. Ortak buton durumları ve ekran başına odak eklendi. Tasarım alanı ScaleBox ile pencereye sığdırıldı.
- Gerçek oyun sistemlerine bağlantı yok. Uzuv kartları örnek veridir; seçim HUD'a döner. Ayar ekranı sistem ayarlarını değiştirmez. Nihai görsel, animasyon ve efekt uygulanmadı.
- Tam Common UI stack / action data / tuş simgeleri / Escape-B geri desteği bu aşamada yok.
- Doğrulama: dört Blueprint yeniden yüklenip derlendi, level ve tek önizleme aktörü kontrol edildi: 0 hata, 0 uyarı.
- PIE içinde butonların BP_OnClicked olayları çağrılarak 11 geçiş doğrulandı: PASS. Bu test fiziksel fare/gamepad gezinmesini veya piksel görünümünü doğrulamaz.
- Görsel önizleme ilk Vulkan shader derlemesinde kaldı; başlatılan önizleme süreci kapatıldı. Ekran görüntüsü veya görsel yerleşim onayı verilmedi.
- Açma / sınırlar: Design/README_Prototype_TR.md. Oluşturma betikleri proje dışındaki kontrol noktasında saklandı; ilk oluşturmadaki widget GUID onarımları nedeniyle bunlar tekrar çalıştırılmamalı. Kaydedilmiş varlıkların son derlemesi temizdir.

## İş: uygulamaları başlatıldıkları masaüstünde aç — 2026-12-11

- Bağımsız sistem kontrol noktası: /home/eurus/.local/share/erashu-uiux-history/20261211-workspace-launch.
- Ortam KDE Plasma 5.27 / X11; üç alan sanal masaüstü değil KDE etkinlikleri.
- Yeni yardımcı: ~/.local/bin/launch-in-current-workspace. Başlatma anındaki etkinliği kaydeder; uygulama pencerelerini o alana atar. Zaten açık Discord/Spotify için aynı pencereyi alana getirir. İzleme en fazla 240 sn.
- Değişen başlatıcılar: ~/.local/bin/workspace-launch ve ~/.local/bin/unreal-version-selector.
- Discord için kullanıcıya özel desktop girdisi eklendi: ~/.local/share/applications/discord.desktop. Sistem genelindeki desktop dosyası değiştirilmedi.
- KWin origin-workspace betiği eklendi ve ~/.config/kwinrc içinde etkinleştirildi. Yeni normal pencereler mevcut etkinliğe, diyaloglar ebeveyninin etkinliğine atanır. Diğer mevcut pencereler topluca taşınmadı.
- Mevcut Discord penceresi kullanıcının o andaki Oyun Geliştirme alanına taşındı. Önceki pencere etkinliği window-before.json dosyasında saklı.
- Doğrulama: Python sözdizimi kontrolü geçti; KWin isScriptLoaded=true; kısa ömürlü Qt test penceresinin etkinliği başlatma anındaki etkinlikle aynı: PASS. Discord etkinlik özelliği de doğrulandı.
- Sınır: Yönlendirilmemiş bir başlatıcıyla zaten açık başka bir tek örnekli uygulamayı çağırmak eski penceresini etkinleştirebilir. Yeni pencere kuralı ve çalışma alanı başlatıcıları kuruldu; bütün üçüncü taraf başlatıcılar değiştirilmedi.
- Bu sistem işi oyun Blueprint'lerini ve haritalarını değiştirmedi.

## Yeni iş başladı: araştırma ve UIUX yeniden tasarımı — 2026-12-11

- Talimat: Arayüz ve HUD düzenini oyuna uygun yeniden tasarla, animasyon/efektleri artır, webde derin araştırma yap.
- Başlangıç kontrol noktası: /home/eurus/.local/share/erashu-uiux-history/20261211-uiux-redesign-v2.
- Önceki tüm UIUX dosyaları, proje/Config ve izlenen dosya özetleri saklandı.
- Yeni çalışmalar Content/UIUX/Revision2 altında; diğer geliştiricilerin oyun dosyaları ve masaüstü ayarları kapsam dışı.
- Silksong, Hades II, Vampire Survivors ekranları görsel incelendi; Xbox erişilebilirlik ve hareket kaynakları okundu. Kararlar Revision2/Design/RESEARCH_TR.md içinde.
- Özgün süs/simge PNG'leri ve Noto font varlıkları eklendi. Ticari oyun görselleri projeye alınmadı.
- Önceki sürümün ilk gerçek görüntüsünde RichText font sorunu görüldü; yeni sürümde gömülü FontFace + UFont kullanılıyor.
- Hızlı görsel kontrol için proje dışında UIUXPreview.uproject oluşturuldu; yalnızca UIUX Content bağlantısını okur. Orijinal render/proje ayarları değiştirilmez.
- İş devam ediyor; tamamlanma ve test sonucu ayrıca eklenecek.

### Revision 2 tamamlandı — 2026-12-11

- Yeni tasarım: tipografi öncelikli ana menü; merkez alanı boş bırakan ayrı/saydam HUD; bölge, etki ve kısa sonuç veren uzuv kartları; duraklatma, sonuç, çalışan hareket ayarı ve iki onay ekranı.
- Native CommonAnimatedSwitcher solması; küçük menü/toz salınımı; odak işaretleri; kart giriş sıralaması ve hover/basma ölçeği; gecikmeli can izi; XP interpolasyonu; kazanım parlaması ve bildirim eklendi.
- Fare ile klavye odağı aynı seçeneğe yönelir. Odak ile hover ayrı izlenir. Root, Enter/Space/gamepad onayını odaktaki eyleme yönlendirir. Esc bağlama göre geri/duraklat/devam davranışı verir. Fiziksel gamepad denenmedi.
- Azaltılmış harekette atmosfer kayması, kart ölçeği ve hasar parlaması durur; odak görünür kalır. Oturumluk UI ayarıdır.
- Türkçe metin ve fontlar gerçek görüntüde kontrol edildi. Desteklenmeyen ok karakteri açık Türkçe karşılaştırma metniyle değiştirildi.
- Noto Sans / Noto Serif, FontFace + UFont varlıkları olarak eklendi; lisans SourceArt/FONT_LICENSE.txt içinde. Ticari oyun varlığı kopyalanmadı.
- Örnek veriler gerçek oyun sistemlerine bağlanmadı. Uzuv seçimi HUD yuvası/bildirim/XP örneğini değiştirir. Yeniden başlama örnek can/XP/son uzvu sıfırlar. Nihai level veya karakter sanatı üretilmedi.
- Content/UIUX/Maps/L_UIUX_Workbench.umap içindeki yalnızca bana ait eski önizleme aktörü, yeni BP_AnatomyPreviewHost ile değiştirildi. Önceki UI varlıkları silinmedi. Ayrı yeni level: /Game/UIUX/Revision2/Maps/L_UIUX_Anatomy.
- Kullanım belgesi güncellendi; ilk stil rehberine yeni sürüm yönlendirmesi eklendi. Tüm diğer proje/oynanış dosyaları başlangıç özetleriyle karşılaştırılacak; sonuç after.json içinde.
- Son paket kontrolünde altı Blueprint yeniden yüklendi/derlendi ve iki UIUX levelindeki host doğrulandı: 0 hata, 0 uyarı. İlk üretim sırasındaki otomatik widget GUID onarımları son kaydedilmiş paket doğrulamasında yoktur.
- Vulkan + Slate çalışan PIE akış/geri bildirim testleri geçti: menü, ayarlar geri dönüşü, azaltılmış hareket, odak korunması, kart seçimi, bildirim, hasar, yeniden başlama ve onay pencereleri. Native klavye Enter, L ve numara seçimi ayrıca görünür önizlemede denendi.
- Statik palette fildişi / ikincil metin / altın / yeşil yazı kontrastları koyu plaka üzerinde sırasıyla 13.76 / 8.62 / 8.01 / 8.91:1 olarak hesaplandı. Bu, tüm olası oyun arka planları için erişilebilirlik sertifikası değildir.
- Görsel kayıt yalnızca UI önizleme penceresinden alındı. Hatalı ilk kayıt denemeleri kullanıcıya sunulmaz; doğrulanmış kayıt previews/ altında.
- Hızlı GPU kontrol projesi: /home/eurus/.local/share/erashu-uiux-preview/UIUXPreview.uproject; Content/UIUX bağlantısı üzerinden aynı varlıkları kullanır. Bu klasör bu işte oluşturulmuştur. Kaynak projeye renderer ayarı yazılmadı.
- Asıl proje editörü L_UIUX_Workbench ile açık bırakıldı. Bu editör oturumu için Vulkan SM5, Substrate/ray tracing/GI/virtual shadow kapatma komut satırı geçersiz kılmaları kullanıldı; DefaultEngine.ini değiştirilmedi. Normal başlatmada projenin kendi renderer ayarları geçerlidir.
- Yedek, kod, test logları, önce/sonra kopyaları ve dosya SHA-256 özetleri: /home/eurus/.local/share/erashu-uiux-history/20261211-uiux-redesign-v2.
- Geri alma: yalnızca bu mesajdan sonra eklenen/değişen dosyaları after.json ile kontrol et; sonradan başkası değiştirmişse üzerine yazma. Bu işin Revision2 klasörünü ve çalışma map/doküman farklarını kapsar; önceki Common UI kurulumu ve masaüstü işi geri alınmaz. Çalışma kayıt geçmişi korunur.

## Yeni iş: ayrıntılı ayarlar ve gerçek 3D uzuv atölyesi — 2026-12-11

- Kullanıcının talimatı: ses/tuş ataması/zorluk dahil ayarları detaylandır; döndürülebilir 3D karakterin pinlerine uzuv sürükleyerek takma sistemi kur.
- Mesaj başlangıcı yedeği: `/home/eurus/.local/share/erashu-uiux-history/20261211-settings-3d-revision3/`. Önceki UIUX paketleri, proje/Config dosyaları ve izlenen dosya SHA-256 özetleri saklandı.
- Yeni bağımsız Runtime eklentisi: `Plugins/ErashuUIUX`. CommonUI kökünü kullanır; Slate ayarlar ve gerçek SceneCapture2D + native drag/drop ekranı sağlar. Projede yalnızca bu UI eklentisi etkinleştirildi.
- Yeni level: `/Game/UIUX/Revision3/Maps/L_UIUX_Assembly`. Mevcut gameplay leveli, karakter, skeleton, Input Action veya Mapping Context varlıkları değiştirilmedi.
- Ayarlar: dört ses kanalı/gerçek test sesleri, birincil ve alternatif tuşlar, çakışma onayı, hassasiyet/ters bakış, pencere/çözünürlük/kalite/FPS/VSync, HUD ölçeği/opaklığı, azaltılmış hareket/hasar parlaması, sonraki yolculuğa geçerli üç zorluk taslağı. SaveGame sürümü ve taslak/uygula/vazgeç işlemleri var.
- Zorluk ve nihai model konumları için isteğe bağlı sorular soruldu; yanıt gelmedi. Zorluk seçenekleri UI testinde hasar çarpanına bağlıdır; ekip gameplay dosyalarına otomatik uygulanmaz.
- Repoda özel modüler karakter bulunmadığından Manny yalnızca önizleme bileşeni olarak okunur. Geçici eklemli 3D uzuvlar kullanılır. Gerçek model/bone/pin/uzuv/uygunluk ayarları `Revision3/DA_Anatomy` veri varlığından değiştirilebilir.
- GDD'nin sıra dışı anatomi hedefi ve kullanıcının istediği serbest takma için örnek katalogdaki tüm uzuvlar altı pine takılabilir. Uygunluk sınırlaması veri bazında isteğe bağlıdır. Varsayılan yeni parça hakkı 1, veriden değiştirilebilir.
- Taslak beden, onaylanmış bedenden ayrıdır. Takılı parçayı taşıma, sökme, geri alma, dolu yuvada değiştirme onayı ve kaydetmeden çıkış vardır. Pin dışına bırakma mevcut bedeni değiştirmez.
- Gerçek GPU önizlemede etiket çakışması, ses satırlarının gereksiz kaydırılması, tuş yazısının küçük kalması, ilk parça eklemesinin geç görünmesi tespit edilip düzeltildi. Saydam UI materyali ve görünürken güncellenen 3D capture kullanılır.
- Önceki CommonUI köküne `NativePanels` bayrağı eklendi; yalnızca yeni host bunu açar. Eski Revision2 leveli eski tuş davranışını korur.
- Dört native otomatik test ilk çalıştırmada geçti: ayar serileştirme/sınırlar, kaynağı değiştirmeden input eksen modifiyerlerinin korunması, atomik uzuv doğrulaması ve yeni yolculukta zorluk geçişi. Son derleme/görsel kontroller aşağıda tamamlanacaktır.
- İş halen doğrulama aşamasında. Son test ve bütünlük sonucu bu kayda eklenecek.

### Revision 3 proje kaydı tamamlandı — 2026-12-11

- Kullanıcı ayrıca değişikliklerin projeye kaydedilmesini istedi. Son kayıt mesajı için ayrı kontrol noktası: `/home/eurus/.local/share/erashu-uiux-history/20261211-save-uiux-revision3/`. Bu nokta, zaten yapılmış Revision3 uygulamasını korur; sonradan yapılan kayıt/belge işlemleri ayrıca geri alınabilir.
- Asıl `ErashuJam.uproject` dosyasındaki yeni UI eklentisi kaydedildi. `L_UIUX_Workbench` yalnızca kendi eski UI preview host'undan native `ErashuUIHost` aktörüne geçirildi. Revision3 ayrı test leveli de diskten yeniden doğrulandı.
- Son native derleme başarılı; 4/4 Automation testi başarılı, 0 hata ve 0 uyarılı test. Asıl projenin iki UI leveli/dört Blueprint'i/model verisi commandlet ile yeniden yüklendi ve doğrulandı.
- Ses %48'e ayarlanıp kaydedildi; bağımsız önizleme yeniden açılınca %48 geri geldi. Bu test profili proje dışındaki UIUXPreview Saved klasöründedir; asıl projenin kullanıcı ayarları değiştirilmedi.
- Görüntü onayında süre dolunca geri dönüş denendi. Önceki pencere konumu için gerçek viewport modu/boyutu yakalanır. Ekran boyutu değişirken otomatik genişlikli düğmelerin satıra bölünmesi düzeltildi.
- HUD parça göstergeleri native akışta onaylanmış Equipment verisinden doldurulur. Başlangıçta takılmamış kol ve bacak ikonları gösterilmez.
- Cooker'ın native LoadObject ile yüklenen UI kaynaklarını bulabilmesi için host üzerinde açık UObject bağımlılıkları tutulur; ortak packaging Config ayarları değiştirilmez. Paketlenmiş dağıtım/Windows build testi bu çalışmanın doğrulanmış kapsamı değildir.
- Kullanım ve ekip bağlantı sözleşmesi Revision3/Design/README_TR.md; test kapsamı TESTS_TR.md. Kaynak input, karakter, skeleton, gameplay leveli veya diğer ekip dosyalarına yazılmadı. Nihai sanat varlıkları gelene kadar gerçek 3D test modelleri kullanılır.

### Son disk/bütünlük kontrolü — 2026-12-12

- Devam talimatından sonra asıl projedeki kayıtlar tekrar okundu: L_UIUX_Workbench ve Revision3/L_UIUX_Assembly native host içeriyor; dört CommonUI Blueprint derleniyor; model verisi/ses/materyaller yerinde.
- Native Automation tekrar çalıştırıldı: rapor JSON'unda 4 başarılı, 0 başarısız, 0 uyarılı. Kalıcı rapor: mesaj yedeği/verification/Automation/index.json.
- tracked-before.json karşılaştırması: görev başlangıcından sonra izlenen dosyalarda sadece ErashuJam.uproject değişti. UI dışındaki ekip dosyaları ve Config dosyalarının SHA-256 özetleri değişmedi.
- after.json, değişen dosya listesi ve son dosya kopyaları hem tam Revision3 yedeğinde hem son kayıt mesajı yedeğinde tutulur. Geri alma sırasında mevcut dosya after özetinden farklıysa başkasının sonradan yaptığı değişikliğin üzerine yazılmaz.

## Canlı projeye UI entegrasyonu — 2026-12-12

- Talimat: “ui sistemini projeye entegre et projeyi bozma ve bu halini yedek al”. Başlamadan 618 dosya / yaklaşık 152.3 MiB proje içeriği ve tüm Git referansları bundle olarak yedeklendi: `/home/eurus/.local/share/erashu-uiux-history/20261212-live-integration-025508/`.
- Yeni runtime köprü modülü `Source/ErashuUIIntegration` eklendi. Var olan `Source/ErashuJam` koduna düzenleme yapılmadı. Proje tanımındaki ek modül haricinde mevcut Config/oynanış varlıkları korunur.
- Sağlık/XP/seviye/form/5 yuva/parça sayaçları gerçek gameplay verisine bağlandı. Menü duraklatması, ayarlar, ölüm, ana menü ve tek tıkla yeniden başlama çalışır.
- Source uzuv ödülü artık bizim 3D CommonUI widget'ını açar. Görsel taslak kaynak karakteri değiştirmez. Onay `SelectLimb/PreviewLimb/ConfirmPlacement`, hızlı tuşlar `PlaceSelectedLimbInEmptySlot`, birleşim `ConfirmFusion` fonksiyonunu kullanır.
- Gerçek karakterin görünür mesh/materyalleri ve gerçek yuva transformları okunup ayrı önizleme aktörüne kopyalanır. Önceki sabit altı pin yerine canlı beş yuva kullanılır; sandbox atölyesi bağımsız olarak korunur.
- Ekibin hızlı 1–5/numpad davranışı korundu; diyalog açıkken arkadan takma engellendi. Mevcut eski parçalar canlı geliştirme ekranından değiştirilmez. Q yeteneği gameplay içinde kalır; runtime giriş kopyalarıyla tuş ayarları bağlanır.
- Ekibin kendi oyun testleri, CommonUI'nın yeniden başlatma sonrasında fareyi menüye yönlendirebildiğini ortaya çıkardı. Root Blueprint'e istenen Input Config dönüşü eklendi; runtime köprü CommonUI yönlendiricisiyle eşlendi. Testlerde yeniden başlatma sonrası gerçek viewport fare girişinin gameplay'e ulaşması doğrulandı.
- Source yenilgi widget'ı/API'si silinmedi; kendi tasarımımız sunum olarak kullanılır. Eski görünüm ve sınıflar oturum kapanışında geri yüklenir. Runtime Root Blueprint'teki LiveSession bayrağı prototip kısayolların canlı veriyi taklit etmesini engeller.
- Ekibin L_NPC haritasından yeni, ayrı `/Game/UIUX/Maps/L_UIUX_LiveIntegration` test kopyası üretildi. Yeni external actor/object paketleri yalnızca UIUX altındadır. Asıl harita kaydedilmedi/değiştirilmedi.
- İlk Vulkan görsel denemesi, açık eski editörle birlikte GPU belleğini tüketti; proje dosyası kaybı olmadı. Eski editör normal kapatma isteğiyle, kaydetme/discard işlemi gerekmeksizin kapandı. Görsel kontroller tek GPU Unreal oturumuyla yürütülür. Kalıcı renderer Config ayarı değiştirilmedi.
- Kullanım ve bağlama sözleşmesi `Content/UIUX/Integration/README_TR.md` içinde. Son test/bütünlük özeti doğrulamadan sonra bu kayda eklenecek.

### Entegrasyon son doğrulaması

- Linux Development Editor derlemesi başarılı. Gerçek PIE oyun akışında 11, ileri akışta 10 kontrol geçti; asıl L_NPC üzerinde de çalıştırıldı.
- Native Editor Automation: 5 başarılı, 0 başarısız. Ekibin Client EncounterFlow ve JamUpgradeFlow testleri de geçti; EncounterFlow içinde mevcut navigasyon/world teardown uyarıları var, test hatası yok. Windows/Shipping paketlemesi çalıştırılmadı.
- Vulkan penceresinde gerçek karakter kopyası ve 5 pin görüldü; karttan pine sürükleme ile duraklatılmış dünyada 3D taslağın güncellendiği görsel olarak doğrulandı.
- Son bütünlük raporu, test çıktıları, ekran görüntüleri ve değişiklik özetleri mesaj yedeğinde saklanır. Geri alma için after.json ile mevcut dosyalar eşleştirilerek sonradan yapılmış ekip değişiklikleri korunmalıdır.

## İki aşamalı dairesel uzuv seçimi — 2026-12-12

- Talep: GTA V silah halkasına benzer, duraklatma/bulanıklık, merkezde gerçek karakter, iki seçimle takma ve 1–5 kısayolları. İlk aşama uzuv; ikinci aşama gerçek beş soket. İkinci halkada seçili uzvun ikonu soket dilimlerinde gösterilir.
- Kullanıcının güncelleme talimatıyla geliştirme durdurulup ayrı stash/kopya alındı; asıl main ef6a7ae → dc0309e fast-forward yapıldı. Dalga, görüş ve can HUD güncellemeleri korundu. Header'daki forward declaration çakışması her iki taraf korunarak çözüldü; stash yedek olarak silinmedi.
- Yalnızca canlı uzuv widget'ının sunumu/girişleri değişti; gameplay/Config/varlık dosyası düzenlenmedi. Yeni SErashuLimbWheel çizim/giriş katmanı mevcut doğrulanan Commit yolunu çağırır. Hover gerçek envanteri değiştirmez.
- Numaralar/numpad her aşamada çalışır, repeat ikinci aşamayı tetiklemez. Esc/sağ tık geri; geçersiz seçim aşamayı ilerletmez. Dolu/uyumsuz soketler pasif; birleşim iki seçimle erişilir. Animasyonlar ReducedMotion tercihini izler.
- Güncel kodda Development Editor derlemesi ve 11 gerçek oyun akışı kontrolü geçti. Fare/numpad dilim seçimleri, model/soket önizlemesi, blur ve duraklatma görsel olarak kontrol edildi.
- Altı Client testinden can HUD, havuz görüşü, dalga ve tehdit defteri testleri geçti. EncounterFlow ve JamUpgradeFlow aynı güncel tabanda radial değişiklikler olmadan da aynı hataları verdi; baseline ve radial raporları yedekte ayrı tutulur. Ekip testleri bu çalışma için değiştirilmedi.
- Tam işlem/yedek kayıt konumu current-radial.txt ile işaretlenen mesaj klasörüdür. Entegrasyon öncesi kopyalar, güncel dc0309e kaynak tabanı ve son farklar ayrı tutulur; geri alma ekip güncellemelerini kaldırmamalıdır.

- Ek kapanış incelemesi: testin 11 kontrolü geçtikten sonra NullRHI Python editörü kapanışında ICU TextBiDi/FSlateTextLayout temizliğinde invalid pointer oluştu. Aynı güncel dc0309e tabanı, radial kodu tamamen çıkarılıp yeniden derlenerek aynı PIE senaryosunda denendi: 11 kontrol geçti, kapanış aynı invalid pointer hatasıyla sonlandı. Bu mevcut otomasyon kapanış sorunu olarak ayrı kaydedilir; temiz kapanış başarısı iddia edilmez. Test kaynakları ve baseline-pie-shutdown.log yedektedir.

## Soket halkası / model yön eşleştirmesi — 2026-12-12

- Talep: üstteki dilimden alt soket seçilmesi düzeltilecek; seçenekler modelin soket görseliyle aynı yönde olmalı.
- Runtime UI mount listesi, karakterin gerçek önizleme kamerasındaki soket açılarıyla saat yönünde sıralanır. Dilim merkezleri doğrudan bu açılardır; sınırlar komşu açıların ortasındadır. Fare hit testi de aynı sınırları kullanır.
- Dilim etiketi/numarası, 1–5 ve numpad seçimi, hover önizleme ve onay aynı mount ID sırasını kullanır. Gameplay'in kendi yuva listesine/datasına yazılmaz. Merkez pinleri numaralandırılır; seçili dilim ve pin arasında çizgi vardır.
- Üst bağlantı yukarıda, omuzlar kendi üst yan yönlerinde, alt bağlantılar aşağıda görsel olarak kontrol edildi. Modelin anatomik solu kameranın sağında görünüyorsa ad ve pin birlikte aynı tarafı izler.
- Derleme başarılı. Gerçek PIE akışında açı sırası, üst/alt yarım düzlem, geçersiz seçim ve seçilen mount ID'sine gerçek takma doğrulanır. Önceden kaydedilmiş NullRHI otomasyon kapanış sorunu ayrıca raporda korunur.
- Mesaj yedeği: `/home/eurus/.local/share/erashu-uiux-history/20261212-145712-socket-wheel-alignment/`. Değişiklikler yalnızca üç canlı UI kaynak dosyası ve bu kayıt belgesindedir.

## Main derleme onarımı — 2026-12-12

- Kullanıcı çalışan sürümü main dalına göndermeyi istedi. ee1e5d4 içinde karakter header değişiklikleri gelmiş, semender uygulamasının cpp değişiklikleri birleşimde kaybolmuştu; DropLimb/PickUpNearestLimb/TickComponent için linker hatası vardı.
- Ekibin 38cb84e commitindeki yalnızca LimbManagerComponent.cpp farkı üç yönlü geri getirildi. Main üzerinde sonradan eklenen GetAttackRangeText, UpdateLegClearance ve ilgili çağrılar korundu. Yeni varlıklar/geçmiş silinmedi; force push kullanılmadı.
- AxolotlCombinations fixture'ı gerçek aksolotlun toplama moduna ayarlandı; arena evrimi davranışı değiştirilmedi. Derleme başarılı; 6 Editor otomasyon testi, 7.776 aksolotl kombinasyonu ve 11 gerçek oyun akışı kontrolü geçti. Önceden kaydedilmiş Python NullRHI kapanış hatası oyun akışı sonucundan ayrı tutulur.
- Yedek: /home/eurus/.local/share/erashu-uiux-history/20261212-152252-main-working-repair/. Tema çalışması ayrı PondTheme worktree'sinde, bu onarıma dahil değil. Açık Stable editörü ayrı 86b6c18 sürümünde kalır.

## Eksik Parça gölet teması ve yeni karakter bağlantısı — 2026-12-12

- Kullanıcının aksolotl/gölet referansına göre krem/mercan/teal palet, yuvarlak düğmeler, Nunito yazı tipi, yeni baş/kol/bacak ikonları ve yazısız menü illüstrasyonu eklendi. Görseller imagegen ile üretildi, font OFL lisansı SourceArt altındadır.
- Tema menüsü mevcut Navigate/ShowScreen ve CommonUI giriş yönlendirmesini kullanır. Ana menü, duraklatma, tur sonu, çıkış/ana menü onayı, ayrıntılı ayarlar, gerçek can ve XP gösterimi temaya uyarlandı. İki aşamalı uzuv/soket halkası ve aynı pin/numara geometrisi korunur.
- Yeni L_Semender levellistede olmadığından eski UI görünüyordu. UI world subsystem bu mapte de mevcut player/limb manager'a bağlanır; karşılaşma gerekliliği kaldırıldı. Karşılaşma/sağlık yoksa oyun aktörü eklenmez, can/XP uydurulmaz; level/Config değiştirilmedi.
- Aksolotlun toplama modundaki dolu soket değişimi mevcut SelectLimb/PreviewLimb/ConfirmPlacement yolunu kullanır. Eski parçanın düşürülmesi gameplay tarafından yapılır. Arena modundaki korumalı ekleme akışı aynı kalır.
- Hover yalnızca yeni draft parçasını çizer; eski envanter yeniden kopyalanıp üst üste çizilmez. Değişecek parçanın sadece önizleme kopyası gizlenir. Kaynak mesh görünürlüğü ve veri varlıklarına yazılmaz. Skeletal attachment bone pivotu gameplay ile aynı referans transformundan okunur.
- İzolasyon: Main onarımı 8dda85d ile ayrı yapıldı. Tema çalışması PondTheme worktree'sinde tamamlandı; Stable 86b6c18 kopyası korunur. Tema yeni native varlıkları mevcut CookDependencies listesiyle erişilebilir; Windows/Shipping testi yapılmadı.
- Linux Development Editor derlemesi başarılı. Eski arena için 11 gerçek oyun akışı kontrolü, yeni aksolotl leveli için menü/katalog/iki seçim/dolu sokete gerçek takma kontrolleri geçti. GPU ekran görüntüleri gerçek oyunda RenderOffscreen + shot showui ile alındı; açık Stable editörüne dokunmadan görsel kontrol yapıldı. Önceden kaydedilmiş NullRHI Python kapanış sorunu işlevsel sonuçlardan ayrı tutulur.
- Mesaj yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-150649-pond-theme/. Kullanım: Content/UIUX/PondTheme/README_TR.md.

## Uzuv bilgi kartları ve ayrık soket haritası — 2026-12-12

- Taban: kullanıcının seçtiği 41e62afcac3aad4e7d9b3fc12f30856c043ff554; çalışma branch'i ui/limb-cards-socket-view. Main değişmedi.
- İlk seçim ekranı gerçek uzuv adı, ikon, açıklama, tür ve mevcut oyun verilerinden alınan özellik değerleriyle bilgi kartlarına dönüştürüldü. İkinci seçim mevcut oyun API'si üzerinden sokete takar; iki seçimli akış korunur.
- Soket ekranı yatay canlılarda ortografik kuşbakışı, dikey canlılarda sırttan görünür. Yalnızca önizleme kopyasının animasyonu sabitlenir. Ayrık numaralı pinler ve büyük soket etiketleri gerçek model bağlantılarına çizgilerle eşlenir. Aktif pin ve etiketi kırmızıdır.
- Fare ve 1–9/0 kısayolları; Esc/sağ tık geri. Geçersiz soketler oyun kurallarına göre devre dışıdır. Ekran geçişleri delegate ile yenilenir.
- Mesaj öncesi altı dosyanın yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-200623-limb-cards-sockets/. Gameplay, level, model ve Config dosyaları değiştirilmedi.
- Linux Development Editor derlemesi başarılı. GPU testinde gerçek uzuv seçenekleriyle kart → soket → takma → oyuna dönme kontrolleri geçti. Bu katalog testinin yalnızca kaydedilmeyen oyun işleminde manual campaign bayrağı kapatıldı; level ve ayarlar diske yazılmadı. NullRHI PIE denemesi ilk menüden çıkışta pause doğrulamasına takıldı ve editör kapanırken eski bellek hatası görüldü; tam test paketi geçmiş sayılmadı. Yengeç/dikey canlılar ve Windows henüz çalıştırılarak doğrulanmadı. Yeni ekran için ayrıca envanter sistemi eklenmedi.

## Nokta ile duraklatma — 2026-12-12

- Kullanıcının talebiyle . (Period) duraklat/devam et kısayolu eklendi. Oyun veya duraklatma sayfasında çalışır; uzuv seçimi ve ayar/tuş atama ekranlarında devreye girmez. Basılı tutma tekrarları yeniden geçiş yapmaz.
- UI-only duraklatma ekranında da çalışması için yerel oyuncu ve oyun viewport odağıyla sınırlı Slate giriş işlemcisi kullanılır. Oyun kapanırken kaldırılır. Esc ve mevcut tuş atamaları korunur.
- L için karakter seviyesi / canlı formu / harita ayrımı kullanıcıya soruldu; cevap gelene kadar mevcut L davranışı değiştirilmedi.
- Mesaj yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-203028-quick-keys/. Önceki uzuv kartı çalışması korunur. Gameplay, level ve Config dosyaları değişmedi.

## L ile bir seviye artırma — 2026-12-12

- Kullanıcı L kısayolunun karakter seviyesini artırmasını netleştirdi. Development sürümünde odak oyun viewport'undayken L tek basışta gerçek Encounter seviyesini +1 artırır; XP korunur, normal Pulse/PendingUpgrades akışı uzuv seçimini açar. Harita veya canlı formu değiştirilmez.
- Giriş işlemcisi L'yi mevcut Assembly kısayolundan önce tüketir. Basılı tutma tekrarları, menü, duraklatma, aktif uzuv seçimi ve Ctrl/Alt/Command kombinasyonları seviye artırmaz. Nokta duraklat/devam et kısayolu korunur. Shipping'de geliştirme kısayolu çalışmaz.
- EnemyEncounter'a küçük DebugAdvanceLevel API'si eklendi; normal düşman ölümü, XP hesabı, level/asset/Config dosyaları değiştirilmedi. Seviye sistemi olmayan L_Semender bölümüne encounter veya düşman eklenmez; bu durumda HUD durumu açıklar.
- Linux Development Editor derlemesi ve L_UIUX_LiveIntegration üzerinde başsız gerçek oyun kontrolü başarılı: ana menüde engelleme, bir seviye artışı/XP koruma, normal uzuv ekranının açılması, seçimde ve pause ekranında engelleme, devamdan sonra ikinci artış. Fiziksel klavye olayı ayrıca otomatik enjekte edilmedi.
- Bu mesaja özel yedek: /home/eurus/.local/share/erashu-uiux-history/20261212-203356-L-level-up/. before/ önceki dosyaları, after/ sonraki dosyaları, doğrulama kayıtları test sonucunu içerir. Main değiştirilmedi, push yapılmadı.

## Yüzen uzuv kartları ve hizalı dairesel soket seçimi — 2026-12-12

- Kullanıcının düzeltmesine göre tam sayfa kart kataloğu ve kenarlarda kutulu soket haritası kaldırıldı. Oyun durduğunda gerçek oyun görüntüsü arka planda bulanık kalır; ortadaki kompakt bilgi kartları kısa, sıralı düşüş ve belirme animasyonuyla açılır. Azaltılmış hareket ayarı animasyonu kapatır.
- İkinci ekran tekrar merkezinde karakter olan dairesel dilimlerdir. Mevcut kuşbakışı/sırttan kamera korunur. Soketlerin açıları önizlemedeki gerçek projeksiyondan hesaplanır; tüm soketleri eşit aralıklarla dağıtan fallback kaldırıldı. Dilim sınırları komşu soket yönlerinin ortasından geçer; numara, hit alanı, soket kimliği ve gerçek takma aynı sıralamayı kullanır. Yazılar dilim içinde ortalanır.
- Aktif uygun dilim kırmızıya döner; aynı soketin model üstündeki pini kırmızı, beyaz çevreli gösterilir ve dilimden o pine çizgi çekilir. Küçük nötr pinler diğer konumları gösterir.
- L_NPC üzerinde gerçek level-up → kart → dairesel soket → takma → oyuna dönme kontrolü geçti. Fiziksel fareyle Sağ ön dilimine gelinerek doğru pin/çizgi/kırmızı vurgu ekran görüntüsünde kontrol edildi. Mevcut L ve . kısayolları, oyun API'leri, level, model ve Config dosyaları bu düzeltmede değiştirilmedi.
- Linux Development Editor derlemesi başarılı. Bu mesaj öncesi UI dosyalarının yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-204824-floating-cards-radial/. Son düzen için ekran görüntüleri ve doğrulama sonucu bu klasöre arşivlenir. Main/push işlemi yapılmadı.

## Sağ alt uzuv HUD düzeni — 2026-12-12

- Kullanıcının geri bildirimiyle büyük 512×145 uzuv paneli 350×86 kompakt şeride indirildi. Boş durumda yalnızca 182×55 “UZUV 0/5” etiketi görünür; boş yuva ikonları ve uzun tür sayaçları gizlenir. Uzuv takıldığında kısa takılı/toplam bilgisi ve yalnızca takılı parçaların ikonları görünür.
- L_NPC gerçek oyun görüntüsünde boş durum görsel olarak kontrol edildi; Linux Development Editor derlemesi başarılı. Takılı ikonların son görünümü ayrı GPU ekran görüntüsüyle doğrulanmadı. Sağlık, XP, seçim akışı ve level dosyaları değiştirilmedi.
- Bu mesaja özel önce/sonra yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-210215-compact-hud/. Geri alma için after.json ile güncel SHA256 karşılaştırılır; yalnızca eşleşen dosyalar before/ kopyasından döndürülür.

## Kompakt HUD, ayrı stat paneli ve evrim onayı — 2026-12-12

- Sağ alt boş uzuv etiketi 136×44, takılı parça şeridi 278×69 tasarım boyutuna indirildi; yazı ve ikon alanları buna göre yerleştirildi. Sağlık paneli genişletildi, yazı boyutu ve sayı aralığı ayarlandı. L_NPC GPU kontrolünde “KRİTİK CAN 20/100” çakışmadan göründü.
- Uzuv kartlarındaki stat satırı kaldırıldı. Kartların altında ayrı stat paneli, üzerine gelinen kartın gerçek hasar/hız/can/menzil/saldırı hızı değerlerini gösterir. L_NPC üzerinde kartlar ve panelin çakışmadığı ekran görüntüsüyle doğrulandı.
- Mevcut kanat/ejder kanadı birleşimi seçildiğinde tam ekran olmayan evrim paneli açılır. Gereken birleşim açıklaması ve sonuç uzvunun gerçek statları gösterilir; onay mevcut ConfirmFusion oyun API'sini kullanır, geri düğmesi kartlara döner. Birleşim koşulu oluşan oyun durumu ayrı GPU görüntüsüyle test edilmedi; normal oyun menüsü ve derleme doğrulandı.
- Yedek: /home/eurus/.local/share/erashu-uiux-history/20261212-211550-hud-stats-evolution/. Level, model ve Config dosyaları bu çalışmada değiştirilmedi. Main/push yapılmadı.

## Kart bonusu ve karakter toplam statları — 2026-12-12

- Kullanıcının düzeltmesine göre her uzuv kartı kendi hasar/hız/can/menzil/saldırı hızı katkısını gösterir. Ayrı panel karakterin mevcut toplamını gösterir; kartın üstüne gelince ilk uygun soketteki olası toplamı hesaplar. Dolu sokette eski uzvun statları düşülür. Son soket ikinci ekranda seçildiği için önizleme başlığı bunu açıkça belirtir.
- Toplam hasar ve saldırı hızı mevcut Encounter temel değerleriyle, menzil Encounter temel menziliyle, hız CharacterMovement MaxWalkSpeed ile, azami can Health bileşeniyle hesaplanır. Var olan oyun stat API'leri kullanılır; gameplay hesapları değişmedi.
- L_NPC GPU kontrolünde Kafa kartındaki Menzil +50, toplam menzili 420→470 gösterdi; derleme başarılı. Takma/soket seçimi önceki sürümdeki gibi çalışır.
- Mesaj öncesi yedek: /home/eurus/.local/share/erashu-uiux-history/20261212-212457-total-stats/. Main ve level dosyaları değiştirilmedi.

## Beş uzuv sonrası vücut evrimi ekranı — 2026-12-12

- Beşinci uzuv takılınca mevcut OnFormEvolved olayı ayrı, tam ekran olmayan evrim panelini açar. Yeni form adı ve karakterin toplam statları gösterilir; Devam düğmesi oyunu sürdürür.
- L_NPC gerçek oyun akışında beş uzuv takılması, panelin açılıp oyunu durdurması ve Devam ile oyuna dönmesi doğrulandı. Linux Development Editor derlemesi başarılıydı.
- Önceki durum yedeği: /home/eurus/.local/share/erashu-uiux-history/20261212-213246-body-evolution-screen/. Bu sürüm a36ad47 commitinde fork/ui/limb-cards-socket-view dalına kaydedildi.

## Güncel main üzerine UI uyarlaması — 2026-12-13

- Taban: origin/main c297762. Ayrı çalışma ağacı /home/eurus/Documents/GameJam_ERASHU_UI_Main ve dal ui/main-common-integration kullanıldı; main dalının dosyaları değiştirilmedi.
- a36ad47 içindeki UI değişiklikleri taşındı. CommonUI önizleme sınıfında main'in FitVisibleMeshes ayarı ile soket inceleme bayrağı birlikte korundu. LiveUI EndPlay içinde main'in RemoveStartupCover temizliği ve evrim paneli temizliği birlikte çalışır.
- Eski UI dalını doğrudan main ile birleştirme denemesinde ikili varlıklar ve gameplay dosyaları çakışıyordu; bu dal yalnızca son UI commitinin sekiz dosyalık farkını taşır. Geri almak için bu dalda uyarlama commitini revert etmek yeterlidir.
- UE 5.8.4 Linux Editor derlemesinde ErashuPreview.cpp, ErashuLiveUI.cpp, EnemyEncounter.cpp ve UI modülü derlendi. Tam derleme, origin/main'de önceden bulunan LimbManagerComponent.cpp:561 satırındaki const FKey kopyası -Werror ile hata sayıldığı için durdu; bu gameplay dosyası değiştirilmedi.

## Ekip main dalına UI aktarımı — 2026-12-13

- Kullanıcının isteğiyle origin/main 9177c96 üzerine 3d4ff05 UI farkı ayrı /home/eurus/Documents/GameJam_ERASHU_MainPush çalışma ağacında uygulandı. Git metin ya da ikili çakışma bildirmedi; mevcut boss, düşman ve menü müziği değişiklikleri korundu.
- Aktarılan fark sekiz UI/bağlantı dosyasıyla sınırlıdır. Geri alma için bu aktarım commit'i main üzerinde revert edilebilir; kaynak fark yedeği /home/eurus/.local/share/erashu-uiux-history/20261213-main-common-integration.patch konumunda tutulur.
- UE 5.8.4 denemesinde UI kaynakları derlendi. Tam proje derlemesi, origin/main'de zaten bulunan PondSpawnData.cpp içindeki VisualMesh, LoopAnimation ve AttackAnimation alanlarının FEncounterEnemyVariant tipinde bulunmaması nedeniyle durdu. Bu ekip dosyalarına dokunulmadı.
- Push öncesi origin/main c675083'e ilerledi; gelen menü müziği asset commit'i bu UI aktarımının tabanına alındı.

## Main editör derleme onarımı — 2026-12-13

- Main cb1b03f derlemesi, PondSpawnData.cpp içindeki VisualMesh/LoopAnimation/AttackAnimation alanlarının FEncounterEnemyVariant yapısında bulunmaması ve LimbManagerComponent.cpp içindeki FKey döngü kopyasının -Werror sayılması nedeniyle duruyordu.
- Eksik üç soft referans FEncounterEnemyVariant sonuna eklendi; mevcut konumsal başlatıcılar ve ekip verileri korundu. FKey döngüsü const referansla değiştirildi; çalışma davranışı değiştirilmedi.
- UE 5.8.4 Linux Development Editor tam derlemesi başarılı. Değişiklikler yalnızca bu iki kaynak dosyası ve bu kayıttadır; geri alma için onarım commit'i revert edilebilir.

## Ekip main UI çalışma doğrulaması — 2026-12-13

- Güncel ekip main `e7643bf` üzerinde tam Editor derlemesi, LFS bütünlük kontrolü ve gerçek L_NPC oyun akışları geçti. Menü/HUD/duraklatma/ayarlar, karttan sokete gerçek takma ve beş uzuv sonrası evrim ayrı ayrı kontrol edildi.
- Sonuçlar ve diğer çalışanlar için tekrar adımları `Content/UIUX/Integration/VALIDATION_2026-12-13_TR.md` dosyasındadır. Bu işlemde oyun kodu, level veya varlık değiştirilmedi; yalnızca doğrulama kaydı eklendi.
