#include <iostream>
#include <memory>
#include <vector>
#include "testapp_config.h"
#ifdef USE_VULKAN_KOMPUTE  
#include <kompute/Kompute.hpp>
#include <shader.hpp>
#include <vulkan/vulkan.hpp>
#include "uniformBufferHelper.h"
#endif 
#include <cstring>




/* int
main()
{
  auto A = std::vector<float>{ 2.0, 4.0, 6.0 };
  auto B = std::vector<float>{ 0.0, 1.0, 2.0 };
  auto C = std::vector<float>(3, 0.0);
  unsigned int num_comp = 4;
  unsigned int img_width = 3;
  unsigned int img_height = 3;
  unsigned int img_width_padded = 8;
  unsigned int img_padding = img_width_padded - img_width;
  // Add a 3x3 single component image to the test - pad ad directed by img_padding
  std::vector<float> vec;
  for (auto i = 0; i < img_width * img_height; ++i) {
      for (auto j = 0; j < num_comp; ++j) // 4 component values
          vec.push_back(float(i));
      // Are we at the end of a row
      if (i % img_width == img_width - 1) {
          // pad as necessary
          for (auto k = 0; k < img_padding; ++k) {
              for (auto j = 0; j < num_comp; ++j)
                  vec.push_back(0.0);
          }
      }
  }
  for (auto f : vec)
      std::cout << f << ' ';

#ifdef USE_VULKAN_KOMPUTE
    kp::Manager mgr;

    auto tensorInA = mgr.tensor(A);
    auto tensorInB = mgr.tensor(B);
    auto tensorOut = mgr.tensor(C);

    // Add a 3x3 single component image to the test
    //std::vector<float> vec{ 0,1,2,3,4,5,6,7,8 };
    //auto image = mgr.image(vec, 3, 3, 1); // reshape to 8x3 - single channel


    std::cout << std::endl;
    auto image = mgr.image(vec, 8, 3, 4); // reshape to 8x3x4 - four channel

    const std::vector<std::shared_ptr<kp::Memory>> params = { image,
                                                              tensorInA,
                                                              tensorInB,
                                                              tensorOut };

    const auto shader = std::vector<uint32_t>(
      shader::SHADER_COMP_SPV.begin(), shader::SHADER_COMP_SPV.end());
    // Workgroup size defaults to param[0].size,1,1
    std::shared_ptr<kp::Algorithm> algo = mgr.algorithm(params, shader, {3,1,1});

    mgr.sequence()
      ->record<kp::OpSyncDevice>(params)
      ->record<kp::OpAlgoDispatch>(algo)
      ->record<kp::OpSyncLocal>(params)
      ->eval();

    // prints "Output {  9  16  27  }"
    std::cout << "GPU Vulkan Output: {  ";
    for (const float& elem : tensorOut->vector()) {
        std::cout << elem << "  ";
    }
    std::cout << "}" << std::endl;

    if (tensorOut->vector() != std::vector<float>{ 9, 16, 27 }) {
        throw std::runtime_error("Result does not match");
    }
#else
    std::cout << "Vulkan kompute not enabled" << std::endl;
    for (auto i = 0; i < A.size(); i++) {
        C[i] = A[i] * B[i];
    }
    auto row_stride = img_width_padded * num_comp;
    for (auto i = 0; i < 3; ++i) {
        auto sum = vec[num_comp *i] + vec[num_comp *i + row_stride] + vec[num_comp *i + row_stride * 2];
        C[i] += sum;
    }
    std::cout << "CPU Output: {  ";
    for (const float& elem : C) {
        std::cout << elem << "  ";
    }
    std::cout << "}" << std::endl;
#endif
    return 0;
} */

// Example.cpp — uses Kompute (C++) + Vulkan-Hpp


//namespace kp = KomputeNamespace; // replace with actual namespace if needed (commonly kp)

//
// Custom Op that issues vkCmdDispatchIndirect using a kp::Tensor
//
class OpIndirectDispatch : public kp::OpBase {
public:
  OpIndirectDispatch(std::shared_ptr<kp::Algorithm> algorithm,
    std::shared_ptr<kp::Tensor> dispatchTensor)
    : mAlgorithm(std::move(algorithm))
    , mDispatchTensor(std::move(dispatchTensor)) {
  }

  // record() will be called by kp::Sequence with a vk::CommandBuffer
  void record(const vk::CommandBuffer& commandBuffer) override {
    // Ensure the indirect buffer is visible to the indirect-read stage.
    // (use access/stage masks appropriate for indirect commands)
    mDispatchTensor->recordPrimaryMemoryBarrier(
      commandBuffer,
      vk::AccessFlagBits::eHostWrite,          // srcAccessMask
      vk::AccessFlagBits::eIndirectCommandRead,// dstAccessMask
      vk::PipelineStageFlagBits::eHost,       // srcStageMask
      vk::PipelineStageFlagBits::eDrawIndirect// dstStageMask (indirect read)
    );

    // Bind the algorithm's pipeline + descriptor sets
    mAlgorithm->recordBindCore(commandBuffer);

    // If you need the algorithm's push constants overridden, use:
    mAlgorithm->recordBindPush(commandBuffer);

    // get the underlying vk::Buffer (DescriptorBufferInfo contains the buffer)
    auto desc = mDispatchTensor->constructDescriptorBufferInfo();

    // issue the indirect dispatch using Vulkan-Hpp
    commandBuffer.dispatchIndirect(desc.buffer, 0);
  }

  void preEval(const vk::CommandBuffer& commandBuffer) override {}
  void postEval(const vk::CommandBuffer& commandBuffer) override {}

private:
  std::shared_ptr<kp::Algorithm> mAlgorithm;
  std::shared_ptr<kp::Tensor>    mDispatchTensor;
};


// The image produced has the data space defined by data_width data_height
// but only the first img_width x img_height is valid data
// the rest is set to 0 padding
std::vector<float> makePaddedImageVector(unsigned int data_width, unsigned int data_height, unsigned int img_width, unsigned int img_height, unsigned int num_comp, float startId = 0.0f) {
  auto total_size = data_width * data_height * num_comp;
  std::vector<float> vec(total_size, 0.0f);

  // fill the image data area with sequential pixel numbers
  float pixId = startId;
  for (auto i = 0; i < img_height; ++i) {
    for (auto j = 0; j < img_width; ++j) {
      for (auto k = 0; k < num_comp; ++k) {
        vec[(i * data_width + j) * num_comp + k] = pixId;
      }
      pixId += 1.0f;
    }
  }
  for (auto f : vec)
    std::cout << f << ' ';
  std::cout << std::endl;
  return vec;
}

struct IterVals {
  float arr[2];
  int plus;
  //int pad;
};

vk::WriteDescriptorSet writeDescriptorSet(
    vk::DescriptorSet dstSet,
    vk::DescriptorType type,
    uint32_t binding,
    vk::DescriptorBufferInfo* bufferInfo) {
    vk::WriteDescriptorSet writeDescriptorSet;
    writeDescriptorSet.dstSet = dstSet;
    writeDescriptorSet.descriptorType = type;
    writeDescriptorSet.dstBinding = binding;
    writeDescriptorSet.pBufferInfo = bufferInfo;
    // Default value in all examples
    writeDescriptorSet.descriptorCount = 1;
    return writeDescriptorSet;
}

int main() {
  auto A = std::vector<float>{ 2.0, 4.0, 6.0, 8.0, 10.0, 12.0, 14.0, 16.0 };
  auto B = std::vector<float>{ 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0 };
  auto C = std::vector<float>(8, 0.0); // allow for the max size output



  // 1) Create Kompute manager (default device selection)
  auto mgr = std::make_shared<kp::Manager>();
  auto tensorInA = mgr->tensor(A);
  auto tensorInB = mgr->tensor(B);

  auto tensorOut = mgr->tensor(C);


  IterVals itv = { { 1.0f, 2.0f }, 89 }; // , 99

  // Create uniform buffer

  UniformBufferHelper ubo(mgr, sizeof(IterVals));



  // Shader example:
  // layout(std140, set = 0, binding = 2) uniform iter_vals { vec2 arr; int plus; } iv;


  //auto iterTensor = mgr.tensorT<IterVals>({ std::vector<IterVals>{ itv } });

  unsigned int num_comp = 4;
  unsigned int img_width = 3;
  unsigned int img_height = 3;
  unsigned int data_width = 8;
  unsigned int data_height = 8;

  auto dimsTensor = mgr->tensorT<uint32_t>(std::vector<uint32_t>{img_width, img_height});

  auto placeholderUbo = mgr->tensorT<uint8_t>(std::vector<uint8_t>(sizeof(IterVals), 0));
  placeholderUbo->setDescriptorType(vk::DescriptorType::eUniformBuffer);

  // Add a 3x3 single component image to the test - pad ad directed by img_padding
  std::vector<float> vec = makePaddedImageVector(data_width, data_height, img_width, img_height, num_comp);
  auto image = mgr->image(vec, data_width, data_height, 4); // reshape data size + num_comp channel

  const std::vector<std::shared_ptr<kp::Memory>> params = {
    image,
    tensorInA,
    tensorInB,
    dimsTensor,
    tensorOut,
    placeholderUbo
  };


  // Create algorithm (you must provide compiled SPIR-V vector<uint32_t>)
  // std::vector<uint32_t> spirv = ...;
  const auto shader = std::vector<uint32_t>(shader::SHADER_COMP_SPV.begin(), shader::SHADER_COMP_SPV.end());
  // auto algorithm = mgr.algorithm(params, spirv, kp::Workgroup({16,1,1}), {}, /*push*/ {});
  std::cout << "create algorithm" << std::endl;
  std::shared_ptr<kp::Algorithm> algo = mgr->algorithm(params, shader); // the algorithm without specified workgroup  {3,1,1} - thisis added in the indirect dispatch dispatch
  // For the example focus we assume `algorithm` already exists:
  //std::shared_ptr<kp::Algorithm> algorithm = /* your algo */ nullptr; // fill in

    // Create descriptor write for uniform
  //vk::DescriptorBufferInfo uboInfo = ubo.descriptorVkInfo();

  // Fill in data
  IterVals vals = { {1.0f, 2.0f}, 55 }; //, 0 };
  ubo.setData(vals, algo, 5);

  /*
  vk::DescriptorSet algDescriptorSet = *algo->getDescriptorSet().get();
  std::vector<vk::WriteDescriptorSet> writes = { vk::WriteDescriptorSet(
      algDescriptorSet,
      5,
      0,
      1,
      vk::DescriptorType::eUniformBuffer,
      nullptr, // no image info
      &uboInfo, // buffer info
      nullptr
  ) };

  mgr->getDevice()->updateDescriptorSets(writes, nullptr); */



  // 3) Create a small tensor to hold the three uint32 dispatch params (groupCountX, Y, Z)
  std::cout << "create dispatch tensor" << std::endl;
  auto dispatchTensor = mgr->tensorT<uint32_t>({ 1u, 1u, 1u }); // default type is eDevice

  // 4) Each iteration: update dispatch params, sync to device and record the Op that dispatches indirect
  uint32_t groupX = 3, groupY = 1, groupZ = 1;
  uint32_t dispatchData[3] = { groupX, groupY, groupZ };
  // 3 corresponds to the first image 3x3

// write the host backing data (setData) writes into tensor's host visible region) 
  // N.B. size must be memory size - i.e. length * sizeof(type)
  dispatchTensor->setData((void*) dispatchData, 3 * sizeof(uint32_t));


  // Build a vector-of-tensors for the sync op
  std::vector<std::shared_ptr<kp::Memory>> paramDispatch = { dispatchTensor };

  std::vector<std::shared_ptr<kp::Memory>> syncOut = { tensorOut };

  // Record to a sequence: copy host->device and then our OpIndirectDispatch that uses the tensor's buffer
  auto seq = mgr->sequence();
  seq->begin();
  seq->record<kp::OpSyncDevice>(paramDispatch);
  seq->record<kp::OpSyncDevice>(params);  // ensure the tensor data got copied to GPU device buffer
  seq->record<OpIndirectDispatch>(algo, dispatchTensor);  //std::make_shared<OpIndirectDispatch>(algo, dispatchTensor))
  seq->record<kp::OpSyncLocal>(syncOut);
  seq->end();

  // The sequence is executed at a later time
  seq->eval(); // synchronous submit and wait

  std::cout << "GPU Vulkan Output: {  ";
  for (const float& elem : tensorOut->vector()) {
    std::cout << elem << "  ";
  }
  std::cout << "}" << std::endl;

  // 5) Update dispatch tensor, image and result to new values
  // Dispatch
  groupX = 6;
  groupY = 6;
  dispatchData[0] = groupX;
  dispatchData[0] = groupY;
  dispatchTensor->setData((void*) dispatchData, 3 * sizeof(uint32_t));
  // Image
  img_width = 6;
  img_height = 6;
  vec = makePaddedImageVector(data_width, data_height, img_width, img_height, num_comp);


  // The syncs are already baked into the sequence - just need to update 
  // the tensor data before eval.
  image->setData((void*) vec.data(), data_width * data_height * num_comp * sizeof(float));

  dimsTensor->setData((void*) std::vector<uint32_t>{img_width, img_height}.data(), 2 * sizeof(uint32_t));
  // Result
  tensorOut->setData((void*) C.data(), 8 * sizeof(float)); //clear tensorOut to see new result

  //update the ubo
  vals = { {1.0f, 2.0f}, 56 }; //, 0 };
  ubo.setData(vals, algo, 5);


  //mgr.sequence()
  //    ->record<kp::OpSyncDevice>({ dimsTensor, dispatchTensor, image, tensorOut })
  //    ->eval();

//6 evaluate the sequence again
  seq->eval();

  // ... check outputs, etc.
  // prints "Output {  9  16  27  }"
  std::cout << "GPU Vulkan Output: {  ";
  for (const float& elem : tensorOut->vector()) {
    std::cout << elem << "  ";
  }
  std::cout << "}" << std::endl;

  // 6) Update dispatch tensor and image and replay 
  groupX = 8;
  groupY = 8;
  dispatchData[0] = groupX;
  dispatchData[0] = groupY;
  dispatchTensor->setData((void*) dispatchData, 3 * sizeof(uint32_t));
  // Image
  img_width = 8;
  img_height = 8;
  vec = makePaddedImageVector(data_width, data_height, img_width, img_height, num_comp);
  image->setData((void*) vec.data(), data_width * data_height * num_comp * sizeof(float));

  dimsTensor->setData((void*) std::vector<uint32_t>{img_width, img_height}.data(), 2 * sizeof(uint32_t));
  // Result
  tensorOut->setData((void*) C.data(), 8 * sizeof(float)); //clear tensorOut to see new result

  //update the ubo
  vals = { {1.0f, 2.0f}, 57 }; //, 0 };
  ubo.setData(vals, algo, 5);
  // sync the new dispatch data
  //mgr.sequence()
  //    ->record<kp::OpSyncDevice>({ dimsTensor, dispatchTensor, image, tensorOut })
  //    ->eval();

  //6 evaluate the sequence again
  seq->eval();

  // ... check outputs, etc.
  // prints "Output {  9  16  27  }"
  std::cout << "GPU Vulkan Output: {  ";
  for (const float& elem : tensorOut->vector()) {
    std::cout << elem << "  ";
  }
  std::cout << "}" << std::endl;

  // 6) Update dispatch tensor and image and replay 
  groupX = 5;
  groupY = 5;
  dispatchData[0] = groupX;
  dispatchData[0] = groupY;
  dispatchTensor->setData((void*) dispatchData, 3 * sizeof(uint32_t));
  // Image
  img_width = 5;
  img_height = 5;
  vec = makePaddedImageVector(data_width, data_height, img_width, img_height, num_comp);
  image->setData((void*) vec.data(), data_width * data_height * num_comp * sizeof(float));

  dimsTensor->setData((void*) std::vector<uint32_t>{img_width, img_height}.data(), 2 * sizeof(uint32_t));
  // Result
  tensorOut->setData((void*) C.data(), 8 * sizeof(float)); //clear tensorOut to see new result

  //update the ubo
  vals = { {1.0f, 2.0f}, 58 }; //, 0 };
  ubo.setData(vals, algo, 5);

  // sync the new dispatch data
  //mgr.sequence()
  //    ->record<kp::OpSyncDevice>({ dimsTensor, dispatchTensor, image, tensorOut })
  //    ->eval();

  //6 evaluate the sequence again
  seq->eval();

  // ... check outputs, etc.
  // prints "Output {  9  16  27  }"
  std::cout << "GPU Vulkan Output: {  ";
  for (const float& elem : tensorOut->vector()) {
    std::cout << elem << "  ";
  }
  std::cout << "}" << std::endl;

  return 0;
}
