# Güncel main UI doğrulaması — 2026-12-13

Taban: ekip deposu `main`, `e7643bf`. Test ortamı: Linux, Unreal Engine 5.8.4, Development Editor ve Vulkan ile 1280×720 oyun çalıştırması. Oyun haritası `/Game/TopDown/L_NPC` idi. Testler yalnızca çalışan oyun örneğini değiştirdi; level, Blueprint ve varlıklar kaydedilmedi.

## Sonuçlar

- Tam `ErashuJamEditor Linux Development` derlemesi başarılı.
- Ana menü oyunu duraklattı; Başla HUD'a geçti ve oyunu sürdürdü. Duraklatma ekranı oyunu durdurdu; ayarlar açıldı ve çıkışta oyun sürdü.
- Gerçek seviye artışı uzuv kartlarını açtı. İlk seçim soket halkasına geçti; dilim sırası ve numaralar gerçek soket kimlikleriyle eşleşti. İkinci seçim seçilen sokete parçayı taktı ve oyun sürdü.
- Beş gerçek uzuvdan sonra tam ekran olmayan beden evrimi paneli açıldı ve oyunu durdurdu. Devam et paneli kapatıp oyunu sürdürdü.
- `git lfs fsck` başarılıydı; `git lfs push --dry-run origin HEAD` gönderilmemiş nesne göstermedi. UI kaynaklarında makineye özel mutlak dosya yolu bulunmadı. CommonUI ve ErashuUIUX eklentileri proje tanımında etkin.

Yerel test çıktıları ve ekran görüntüleri `/home/eurus/.local/share/erashu-uiux-history/verification-20261213-main/` konumundadır. Oyun başındaki ekran görüntülerinde Unreal'ın ilk shader hazırlama metni görülebilir; bu oyun arayüzünün parçası değildir.

Windows/Shipping derlemesi bu Linux ortamında çalıştırılmadı. Karşı tarafta ilk açılışta Unreal Engine 5.8 ve Git LFS ile tam çekilmiş proje gerekir.
