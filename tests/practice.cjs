// Optional visual and interaction smoke test. Only opens the local practice page.
const assert = require("node:assert/strict");
const { pathToFileURL } = require("node:url");
const path = require("node:path");
const { chromium } = require("playwright");

async function main() {
  const browser = await chromium.launch({ headless: true });
  try {
    for (const width of [1280, 360]) {
      const page = await browser.newPage({ viewport: { width, height: 900 }, offline: true });
      const errors = [];
      page.on("pageerror", (error) => errors.push(error.message));
      page.on("request", (request) => {
        if (!request.url().startsWith("file:")) errors.push(request.url());
      });
      const url = pathToFileURL(path.resolve(__dirname, "../practice/index.html"));
      await page.goto(url.href);
      await page.evaluate(() => document.fonts.ready);
      const field = page.locator("#practice-field");
      for (const scheme of ["light", "dark"]) {
        await page.locator(`button[data-scheme="${scheme}"]`).click();
        for (const step of ["latin", "tab", "commit"]) {
          await page.locator(`button[data-step="${step}"]`).click();
          await page.evaluate(() => Promise.all([...document.images].map((image) => {
            image.loading = "eager";
            return image.decode();
          })));
          assert.equal(await page.locator("html").getAttribute("data-scheme"), scheme);
          assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), width);
        }
      }
      let checked = 0;
      for (const group of ["numbers", "everyday", "endings"]) {
        await page.locator(`button[data-set="${group}"]`).click();
        const rows = page.locator(".lesson");
        assert.equal(await rows.count(), 9);
        for (const row of await rows.all()) {
          await row.click();
          const arabic = await page.locator("#arabic").textContent();
          assert.equal(arabic, await row.locator("bdi").textContent());
          await field.fill(arabic + " ");
          assert.ok(await page.locator("#continue").isVisible());
          await page.locator("#clear").click();
          assert.equal(await field.inputValue(), "");
          assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), width);
          checked++;
        }
      }
      assert.deepEqual(errors, []);
      console.log(`${width}px: ${checked} examples, light and dark images, offline, no horizontal overflow`);
      await page.close();
    }
  } finally {
    await browser.close();
  }
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
