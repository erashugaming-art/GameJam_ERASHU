# Canlı oyun UI entegrasyonu

`/Game/TopDown/L_NPC` levelini açıp **Play**'e bas. Ana menü artık gerçek oyun üzerinde açılır.
`Lvl_TopDown` ve `Level_TP_Beyza` haritaları da desteklenir. Ayrı doğrulama haritası:
`/Game/UIUX/Maps/L_UIUX_LiveIntegration`.

## Bağlanan akışlar

- Yolculuğa başla: gerçek karakter/karşılaşma çalışır. HUD gerçek canı, XP'yi, seviyeyi, formu, beş yuvayı ve biriken uzuv/kanat sayaçlarını okur.
- Esc veya yeniden atanan duraklatma tuşu: oyun gerçekten durur. Ayarlardan dönüş, devam ve ana menü onayı bağlıdır.
- XP ile seviye yükselince ekibin `LimbManagerComponent` sistemi bizim CommonUI 3D ekranını açar.
- Katalog, o geliştirme hakkı için gerçek oyunun ürettiği seçeneklerden gelir. Pinler gerçek `LimbSlotComponent` konumlarından okunur.
- Canlı geliştirme ekranı iki aşamalı dairesel menüdür. İlk halkada uzvu, ikinci halkada soketi seç: ikinci geçerli seçim anında takar ve oyuna döndürür. Ayrı bir onay düğmesi yoktur.
- Oyun ekran boyunca duraklar; arka plan Slate Background Blur ile bulanıklaşır. Merkezde gerçek karakterin ayrı 3D kopyası, ikinci aşamada gerçek soket pinleri bulunur. Bir dilimin üzerine gelmek sadece görsel taslak oluşturur.
- **1–5/numpad** mevcut aşamadaki numaralı dilimi seçer. Fare ve klavye karıştırılabilir. Tuş basılı tutulunca tekrarlanan olay ikinci aşamayı otomatik onaylamaz.
- **Sağ tık/Esc** ikinci aşamadan uzuv seçimine döner; ilk aşamada vazgeçip oyuna döner. Dairenin ortasına/dışına tıklama işlem yapmaz. Dolu veya uygun olmayan soketler pasiftir; gameplay doğrulaması aşılamaz.
- Takma yine mevcut `SelectLimb → PreviewLimb → ConfirmPlacement` yolunu kullanır. Mevcut parçalar değişmez. Bağımsız sandbox levelindeki sürükle-bırak atölyesi korunur.
- Beş parçada evrim ve kanat birleşimi gameplay tarafından hesaplanır. Birleşim seçeneği mevcutsa ilk halkadaki Birleşim → ikinci halkadaki Birleştir seçimiyle kullanılabilir.
- Gerçek ölüm, tasarlanmış yenilgi ekranına geçer. Yeniden başla/R aynı leveli taze karakterle doğrudan tekrar başlatır.
- **L** geliştirme kısayolu, ekibin prototipi gibi geliştirme derlemelerinde bulunur. Shipping'de geliştirme ekranı XP ödülüyle açılır. **Q** kanat yeteneği mevcut sistemde kalır ve ayarlardan yeniden atanabilir.

## Ayarlar

Kaydedilmiş UI tercihleri aynı SaveGame kaydını kullanır. Canlı kontrollerde, aktif giriş bağlamında gerçekten bulunan eylemler gösterilir; desteklenmeyen WASD/zıplama ayarları vaat edilmez. Fare hassasiyeti ve ters Y, sandbox 3D incelemede kullanılır. Canlı menüde hareket azaltma tercihi geçiş/hover animasyonlarını kapatır.

Giriş varlıkları değiştirilmez. Aktif oyun Mapping Context'lerinin runtime kopyaları hazırlanır; öncelikler ve eksen/trigger modifiyerleri korunur. CommonUI, oyunda **All**, menü ve 3D seçimde **Menu** yapılandırmasını kullanır. Yeniden başlatma sonrasında fare girişinin oyuna ulaşması ayrıca test edilmiştir.

Zorluk, yeni yolculuk başında karşılaşmanın temel gelen hasarını Rahat .75 / Standart 1 / Zorlu 1.35 ile ölçekler. Devam eden yolculuğun zorluğu ayarlar ekranında değiştirilmez. Bu işlem yalnızca runtime karşılaşma örneğine uygulanır.

Ana ses ve UI test sesleri bağlıdır. Yeni müzik/efekt kaynakları eklenirken mevcut `SC_Music`, `SC_Effects`, `SC_Interface` ses sınıfları kullanılmalıdır; henüz eklenmemiş müzik içeriği oluşturulmadı.

## Korunan proje sınırları

- Mevcut `Source/ErashuJam`, karakter/düşman/sağlık/input Blueprint'leri, level ve Config dosyaları değiştirilmedi.
- Yeni `Source/ErashuUIIntegration` modülü, mevcut gameplay modülü ile UI eklentisi arasında köprü kurar. Proje tanımına bu runtime modülü eklendi.
- Karakterin 3D görünümü görünür mesh bileşenlerinden okunarak ayrı, çarpışmasız bir inceleme aktörüne kopyalanır. Kaynak mesh/skeleton/materyal değiştirilmez. Testteki motor ızgara materyali sadece UI önizlemesinde nötr materyalle gösterilir.
- Gerçek ekipman tek veri kaynağı olan `LimbManagerComponent` içinde kalır. UI, mevcut `AttachedLimbs` alanını tür kontrolüyle yalnızca okur; işlemleri gameplay'in public fonksiyonlarıyla yapar. Bu alanın adı/türü ekip tarafından değiştirilirse köprünün okuma uyarlaması güncellenmelidir.
- Yalnızca canlı örneğin `UpgradeWidgetClass` alanı geçici olarak değiştirilir; önceki sınıf saklanıp oturum kapanınca geri yüklenir. Eski sayaçlar UI çakışmasını önlemek için geçici gizlenir ve geri yüklenir.
- Gameplay'in kendi yenilgi widget'ı/yeniden başlatma API'si korunur. Sunumu yerine bizim ekran gösterilir; `IsDefeatScreenVisible` sözleşmesi ve R/yeniden başlatma davranışı çalışır.
- UI entegrasyon aktörü yalnızca desteklenen oyun haritalarında, runtime'da oluşturulur; mevcut levellere aktör kaydedilmez. Başka bir harita eklenecekse `UErashuLiveUISubsystem::OnWorldBeginPlay` harita listesi güncellenir.

## Yedek ve doğrulama

Entegrasyon öncesi tam proje dosyaları ve Git bundle:
`/home/eurus/.local/share/erashu-uiux-history/20261212-live-integration-025508/`.
`before/` kaynak/Content/Config/Plugins/Binaries dosyalarını, `before.json` SHA-256 özetlerini içerir. Yeniden üretilebilen Saved/Intermediate/DDC klasörleri kaynak yedeğine dahil değildir.

Geri almada yalnızca bu işin değişiklikleri `after.json` ile karşılaştırılmalı; başka birinin sonradan değiştirdiği dosyanın üzerine yazılmamalı.

Linux UE 5.8.4 Editor derlemesi, ayrı UI leveli, asıl L_NPC akışları ve ekibin mevcut oyun testleri doğrulanır. Windows/Shipping paket derlemesi bu çalışmada çalıştırılmamıştır. Test raporları ve görsel kanıtlar yedeğin `verification` klasörüne kopyalanır.
